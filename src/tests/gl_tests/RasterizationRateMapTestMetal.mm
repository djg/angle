//
// Copyright 2023 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// ImageTestMetal:
//   Tests the correctness of eglImage with native Metal texture extensions.
//

#include "test_utils/ANGLETest.h"

#include "common/mathutil.h"
#include "test_utils/gl_raii.h"
#include "util/EGLWindow.h"

#include <CoreFoundation/CoreFoundation.h>
#include <Metal/Metal.h>

@protocol MTLRasterizationRateMapDescriptorSPI
@property(nonatomic) float minFactor;
@property(nonatomic) MTLMutability mutability;
@property(nonatomic) BOOL skipSampleValidationAndApplySampleAtTileGranularity;
@end

namespace angle
{
namespace
{
constexpr int kTileSize                        = 32;
constexpr int kWindowWidth                     = 8 * kTileSize;
constexpr int kWindowHeight                    = kWindowWidth;
constexpr int kZones                           = 7;
constexpr float kQuality[kZones]               = {0.24f, 0.24f, 0.24f, 0.24f, 0.49f, 0.49f, 0.49f};
constexpr int kViewportWidth                   = 3 * kTileSize;
constexpr int kViewportHeight                  = 3 * kTileSize;
constexpr char kVariableRasterizationRateExt[] = "GL_ANGLE_rasterization_rate_map_metal";
constexpr char kVS[]                           = R"(precision highp float;
attribute vec4 position;
varying vec2 texcoord;

void main()
{
    gl_Position = position;
    texcoord = (position.xy * 0.5) + 0.5;
})";
constexpr char kCheckerBoardFS[]               = R"(
precision highp float;
varying vec2 texcoord;
uniform vec2 u_resolution;
uniform float u_checkCount;

void main()
{
    vec2 uv = texcoord * u_checkCount;

    float u = 1.0 - floor(mod(uv.x, 2.0));
    float v = 1.0 - floor(mod(uv.y, 2.0));
    vec3 col = vec3(1.0);

    if(u == 1.0 && v < 1.0 || v == 1.0 && u < 1.0) {
        col = vec3(0.);
    }
    gl_FragColor = vec4(col,1.0);
})";
}  // anonymous namespace

class ScopeMetalRasterizationRateMapRef : angle::NonCopyable
{
  public:
    explicit ScopeMetalRasterizationRateMapRef(id<MTLRasterizationRateMap> &&map) : mMap(map) {}

    ~ScopeMetalRasterizationRateMapRef()
    {
        if (mMap)
        {
            release();
            mMap = nil;
        }
    }

    operator GLMTLRasterizationRateMapANGLE() const
    {
        return reinterpret_cast<GLMTLRasterizationRateMapANGLE>(mMap);
    }

    NSUInteger retainCount() const { return mMap.retainCount; }

    NSUInteger layerCount() const { return mMap.layerCount; }
    MTLSize screenSize() const { return mMap.screenSize; }
    MTLSize physicalGranularity() const { return mMap.physicalGranularity; }
    MTLSize viewportSize() const { return [mMap physicalSizeForLayer:0]; }
    MTLCoordinate2D mapScreenToView(MTLCoordinate2D screenCoord)
    {
        return [mMap mapScreenToPhysicalCoordinates:screenCoord forLayer:0];
    }
    MTLCoordinate2D mapViewToScreen(MTLCoordinate2D viewCoord)
    {
        return [mMap mapPhysicalToScreenCoordinates:viewCoord forLayer:0];
    }

  private:
    void release()
    {
#if !__has_feature(objc_arc)
        [mMap release];
#endif
    }

    id<MTLRasterizationRateMap> mMap = nil;
};

ScopeMetalRasterizationRateMapRef CreateMetalRasterizationRateMap(id<MTLDevice> deviceMtl,
                                                                  int width,
                                                                  int height,
                                                                  int horizontalCount,
                                                                  const float *horizontal,
                                                                  int verticalCount,
                                                                  const float *vertical,
                                                                  bool tileGranularity)
{
    @autoreleasepool
    {
        MTLRasterizationRateLayerDescriptor *rrLayer = [[MTLRasterizationRateLayerDescriptor alloc]
            initWithSampleCount:MTLSizeMake(horizontalCount, verticalCount, 0)
                     horizontal:horizontal
                       vertical:vertical];
        MTLRasterizationRateMapDescriptor *rrDesc    = [MTLRasterizationRateMapDescriptor
            rasterizationRateMapDescriptorWithScreenSize:MTLSizeMake(width, height, 0)
                                                   layer:rrLayer];
        rrDesc.label                                 = @"Test RasterizationRate";

        if (tileGranularity)
        {
            id<MTLRasterizationRateMapDescriptorSPI> rrDescSPI =
                (id<MTLRasterizationRateMapDescriptorSPI>)rrDesc;
            rrDescSPI.skipSampleValidationAndApplySampleAtTileGranularity = YES;
            rrDescSPI.mutability                                          = MTLMutabilityDefault;
            rrDescSPI.minFactor                                           = 0.01;
        }

        return ScopeMetalRasterizationRateMapRef(
            [deviceMtl newRasterizationRateMapWithDescriptor:rrDesc]);
    }
}

class RasterizationRateMapTestMetal : public ANGLETest<>
{
  protected:
    RasterizationRateMapTestMetal()
    {
        setWindowWidth(kWindowWidth);
        setWindowHeight(kWindowHeight);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
        setConfigDepthBits(24);
    }

    void testSetUp() override
    {
        mProgram = CompileProgram(kVS, kCheckerBoardFS);
        if (!mProgram)
        {
            FAIL() << "shader compilation failed.";
        }
        mUniformResolutionLocation = glGetUniformLocation(mProgram, "u_resolution");
        mUniformCheckCountLocation = glGetUniformLocation(mProgram, "u_checkCount");

        ASSERT_GL_NO_ERROR();
    }

    void testTearDown() override {}

    id<MTLDevice> getMtlDevice()
    {
        EGLAttrib angleDevice = 0;
        EGLAttrib device      = 0;
        EXPECT_EGL_TRUE(
            eglQueryDisplayAttribEXT(getEGLWindow()->getDisplay(), EGL_DEVICE_EXT, &angleDevice));

        EXPECT_EGL_TRUE(eglQueryDeviceAttribEXT(reinterpret_cast<EGLDeviceEXT>(angleDevice),
                                                EGL_METAL_DEVICE_ANGLE, &device));

        return (__bridge id<MTLDevice>)reinterpret_cast<void *>(device);
    }

    template <size_t W, size_t H>
    ScopeMetalRasterizationRateMapRef createMetalRasterizationRateMap(int width,
                                                                      int height,
                                                                      const float (&horizontal)[W],
                                                                      const float (&vertical)[H],
                                                                      bool tileGranularity = false)
    {
        id<MTLDevice> device = getMtlDevice();

        return CreateMetalRasterizationRateMap(device, width, height, W, horizontal, H, vertical,
                                               tileGranularity);
    }

    template <size_t W, size_t H>
    ScopeMetalRasterizationRateMapRef createMetalRasterizationRateMap(
        int width,
        int height,
        const std::array<float, W> &horizontal,
        const std::array<float, H> &vertical,
        bool tileGranularity = false)
    {
        id<MTLDevice> device = getMtlDevice();

        return CreateMetalRasterizationRateMap(device, width, height, W, horizontal.data(), H,
                                               vertical.data(), tileGranularity);
    }

    GLuint mProgram;
    GLint mUniformResolutionLocation;
    GLint mUniformCheckCountLocation;
};

TEST_P(RasterizationRateMapTestMetal, Binding)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled(kVariableRasterizationRateExt));

    GLFramebuffer fbo;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    EXPECT_GL_NO_ERROR();

    EXPECT_EQ(glGetFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER), nullptr);

    auto rateMapMtl =
        createMetalRasterizationRateMap(kWindowWidth, kWindowHeight, kQuality, kQuality);
    EXPECT_EQ(rateMapMtl.retainCount(), 1ul);

    glFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER, rateMapMtl);
    EXPECT_GL_NO_ERROR();
    EXPECT_EQ(rateMapMtl.retainCount(), 2ul);

    EXPECT_EQ(glGetFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER), rateMapMtl);
}

// Test that the rasterization rate map affects the rendering to fbo bound
// attachments.
TEST_P(RasterizationRateMapTestMetal, Rendering)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled(kVariableRasterizationRateExt));
    EXPECT_GL_NO_ERROR();

    auto rateMapMtl =
        createMetalRasterizationRateMap(kWindowWidth, kWindowHeight, kQuality, kQuality);
    auto screenSize = rateMapMtl.screenSize();
    EXPECT_EQ(screenSize.width, static_cast<NSUInteger>(kWindowWidth));
    EXPECT_EQ(screenSize.height, static_cast<NSUInteger>(kWindowHeight));
    auto viewportSize = rateMapMtl.viewportSize();
    EXPECT_EQ(viewportSize.width, static_cast<NSUInteger>(kViewportWidth));
    EXPECT_EQ(viewportSize.height, static_cast<NSUInteger>(kViewportHeight));

    GLTexture rbColor;
    glBindTexture(GL_TEXTURE_2D, rbColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, viewportSize.width, viewportSize.height, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, nullptr);

    GLFramebuffer fbo;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rbColor, 0);
    EXPECT_GL_NO_ERROR();

    glFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER, rateMapMtl);
    EXPECT_GL_NO_ERROR();

    glScissor(0, 0, screenSize.width, screenSize.height);
    glViewport(0, 0, screenSize.width, screenSize.height);

    glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    EXPECT_GL_NO_ERROR();

    glUseProgram(mProgram);
    if (mUniformResolutionLocation != -1)
        glUniform2f(mUniformResolutionLocation, viewportSize.width, viewportSize.height);
    if (mUniformCheckCountLocation != -1)
        glUniform1f(mUniformCheckCountLocation, 9.0f);
    drawQuad(mProgram, "position", 0.5f);

    // Sample a selection of pixels to confirm the expected warped checkerboard rendering
    for (int o : std::array{6, 38, 67})
    {
        EXPECT_PIXEL_COLOR_NEAR(o + 0, o + 0, GLColor::white, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 1, o + 0, GLColor::black, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 0, o + 1, GLColor::black, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 1, o + 1, GLColor::white, 1.0);
    }
}

// Test that rasterization rate map only affects the rendering to attachments
// that it's bound to.
TEST_P(RasterizationRateMapTestMetal, MapAffectsBoundFBOOnly)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled(kVariableRasterizationRateExt));
    EXPECT_GL_NO_ERROR();

    auto rateMapMtl =
        createMetalRasterizationRateMap(kWindowWidth, kWindowHeight, kQuality, kQuality);
    auto screenSize = rateMapMtl.screenSize();
    EXPECT_EQ(screenSize.width, static_cast<NSUInteger>(kWindowWidth));
    EXPECT_EQ(screenSize.height, static_cast<NSUInteger>(kWindowHeight));
    auto viewportSize = rateMapMtl.viewportSize();
    EXPECT_EQ(viewportSize.width, static_cast<NSUInteger>(kViewportWidth));
    EXPECT_EQ(viewportSize.height, static_cast<NSUInteger>(kViewportHeight));

    GLTexture rbColor;
    glBindTexture(GL_TEXTURE_2D, rbColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, viewportSize.width, viewportSize.height, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, nullptr);

    GLFramebuffer fboWithMap;
    glBindFramebuffer(GL_FRAMEBUFFER, fboWithMap);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rbColor, 0);
    glFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER, rateMapMtl);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer fboWithoutMap;
    glBindFramebuffer(GL_FRAMEBUFFER, fboWithoutMap);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rbColor, 0);
    EXPECT_GL_NO_ERROR();

    glScissor(0, 0, viewportSize.width, viewportSize.height);
    glViewport(0, 0, viewportSize.width, viewportSize.height);

    glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    EXPECT_GL_NO_ERROR();

    glUseProgram(mProgram);
    if (mUniformResolutionLocation != -1)
        glUniform2f(mUniformResolutionLocation, viewportSize.width, viewportSize.height);
    if (mUniformCheckCountLocation != -1)
        glUniform1f(mUniformCheckCountLocation, 9.0f);
    drawQuad(mProgram, "position", 0.5f);

    // Sample a selection of pixels to confirm the expected unwarped checkerboard rendering
    for (int o : std::array{20, 52, 74})
    {
        EXPECT_PIXEL_COLOR_NEAR(o + 0, o + 0, GLColor::white, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 1, o + 0, GLColor::black, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 0, o + 1, GLColor::black, 1.0);
        EXPECT_PIXEL_COLOR_NEAR(o + 1, o + 1, GLColor::white, 1.0);
    }
}

TEST_P(RasterizationRateMapTestMetal, Advanced)
{
    ANGLE_SKIP_TEST_IF(!EnsureGLExtensionEnabled(kVariableRasterizationRateExt));
    EXPECT_GL_NO_ERROR();

    constexpr std::array<float, 2 * 59> horizontalSamples = {
        0.080201, 0.103560, 0.129032, 0.157635, 0.188235, 0.222222, 0.260163, 0.301887, 0.351648,
        0.450704, 0.533333, 0.640000, 0.780488, 0.888889, 0.888889, 0.914286, 0.914286, 0.941177,
        0.941177, 0.941177, 0.969697, 0.969697, 0.969697, 0.969697, 1.000000, 1.000000, 1.000000,
        1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000,
        0.969697, 0.969697, 0.969697, 0.969697, 0.941177, 0.941177, 0.941177, 0.914286, 0.914286,
        0.888889, 0.888889, 0.864865, 0.842105, 0.842105, 0.800000, 0.666667, 0.561404, 0.477612,
        0.405063, 0.347826, 0.273504, 0.233577, 0.195122, 0.173913, 0.206452, 0.242424, 0.283186,
        0.329897, 0.432432, 0.516129, 0.615385, 0.744186, 0.888889, 0.888889, 0.914286, 0.914286,
        0.941177, 0.941177, 0.941177, 0.969697, 0.969697, 0.969697, 0.969697, 1.000000, 1.000000,
        1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000,
        1.000000, 0.969697, 0.969697, 0.969697, 0.969697, 0.941177, 0.941177, 0.941177, 0.914286,
        0.914286, 0.888889, 0.888889, 0.864865, 0.864865, 0.842105, 0.820513, 0.695652, 0.581818,
        0.492308, 0.421053, 0.359551, 0.273504, 0.231884, 0.196319, 0.163265, 0.133891, 0.107383,
        0.083333,
    };
    constexpr std::array<float, 57> verticalSamples = {
        0.152381, 0.183908, 0.220690, 0.262295, 0.307692, 0.385542, 0.457143, 0.551724, 0.680851,
        0.800000, 0.820513, 0.842105, 0.842105, 0.864865, 0.888889, 0.888889, 0.914286, 0.914286,
        0.941177, 0.941177, 0.941177, 0.969697, 0.969697, 0.969697, 0.969697, 1.000000, 1.000000,
        1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000, 1.000000,
        1.000000, 0.969697, 0.969697, 0.969697, 0.969697, 0.941177, 0.941177, 0.941177, 0.914286,
        0.914286, 0.888889, 0.761905, 0.640000, 0.551724, 0.470588, 0.405063, 0.333333, 0.290909,
        0.250000, 0.213333, 0.181818,
    };

    constexpr int kScreenWidth    = 8130;
    constexpr int kScreenHeight   = 3262;
    constexpr int kPhysicalWidth  = 3776;
    constexpr int kPhysicalHeight = 1824;

    auto rateMapMtl = createMetalRasterizationRateMap(kScreenWidth, kScreenHeight,
                                                      horizontalSamples, verticalSamples, true);
    auto screenSize = rateMapMtl.screenSize();
    EXPECT_EQ(screenSize.width, static_cast<NSUInteger>(kScreenWidth));
    EXPECT_EQ(screenSize.height, static_cast<NSUInteger>(kScreenHeight));
    auto viewportSize = rateMapMtl.viewportSize();
    EXPECT_EQ(viewportSize.width, static_cast<NSUInteger>(kPhysicalWidth));
    EXPECT_EQ(viewportSize.height, static_cast<NSUInteger>(kPhysicalHeight));

    GLRenderbuffer rbColorMS;
    glBindRenderbuffer(GL_RENDERBUFFER, rbColorMS);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_RGBA8, kPhysicalWidth, kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer rbDepthStencilMS;
    glBindRenderbuffer(GL_RENDERBUFFER, rbDepthStencilMS);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH24_STENCIL8, kPhysicalWidth,
                                     kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer fboMS;
    glBindFramebuffer(GL_FRAMEBUFFER, fboMS);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbColorMS);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                              rbDepthStencilMS);
    glFramebufferMTLRasterizationRateMapANGLE(GL_FRAMEBUFFER, rateMapMtl);
    EXPECT_GL_NO_ERROR();
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER),
              static_cast<unsigned>(GL_FRAMEBUFFER_COMPLETE));

    GLRenderbuffer rbColor;
    glBindRenderbuffer(GL_RENDERBUFFER, rbColor);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, kPhysicalWidth, kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer rbDepthStencil;
    glBindRenderbuffer(GL_RENDERBUFFER, rbDepthStencil);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, kPhysicalWidth, kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer fbo;
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbColor);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                              rbDepthStencil);
    EXPECT_GL_NO_ERROR();
    EXPECT_EQ(glCheckFramebufferStatus(GL_FRAMEBUFFER),
              static_cast<unsigned>(GL_FRAMEBUFFER_COMPLETE));

    glBindFramebuffer(GL_FRAMEBUFFER, fboMS);

    glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    glViewport(0, 0, kScreenWidth / 2, kScreenHeight);
    glScissor(0, 0, kScreenWidth / 2, kScreenHeight);
    glEnable(GL_SCISSOR_TEST);
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    EXPECT_GL_NO_ERROR();

    glViewport(kScreenWidth / 2, 0, kScreenWidth / 2, kScreenHeight);
    glScissor(kScreenWidth / 2, 0, kScreenWidth / 2, kScreenHeight);
    glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    EXPECT_GL_NO_ERROR();

    glDisable(GL_SCISSOR_TEST);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fboMS);
    glBlitFramebuffer(0, 0, kPhysicalWidth, kPhysicalHeight, 0, 0, kPhysicalWidth, kPhysicalHeight,
                      GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT,
                      GL_NEAREST);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer cbLeftEye;
    glBindRenderbuffer(GL_RENDERBUFFER, cbLeftEye);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, kPhysicalWidth / 2, kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer cbRightEye;
    glBindRenderbuffer(GL_RENDERBUFFER, cbRightEye);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, kPhysicalWidth / 2, kPhysicalHeight);
    EXPECT_GL_NO_ERROR();

    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);

    GLFramebuffer fbLayered;
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbLayered);
    glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              cbLeftEye);
    EXPECT_GL_NO_ERROR();
    EXPECT_EQ(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER),
              static_cast<unsigned>(GL_FRAMEBUFFER_COMPLETE));

    glBlitFramebuffer(0, 0, kPhysicalWidth / 2, kPhysicalHeight, 0, 0, kPhysicalWidth / 2,
                      kPhysicalHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    EXPECT_GL_NO_ERROR();

    glFramebufferRenderbuffer(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              cbRightEye);
    EXPECT_GL_NO_ERROR();
    EXPECT_EQ(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER),
              static_cast<unsigned>(GL_FRAMEBUFFER_COMPLETE));

    glBlitFramebuffer(kPhysicalWidth / 2, 0, kPhysicalWidth, kPhysicalHeight, 0, 0,
                      kPhysicalWidth / 2, kPhysicalHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    EXPECT_GL_NO_ERROR();

    glFinish();
}

// Use this to select which configurations (e.g. which renderer, which GLES major version) these
// tests should be run against.
ANGLE_INSTANTIATE_TEST(RasterizationRateMapTestMetal, ES2_METAL(), ES3_METAL());

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(RasterizationRateMapTestMetal);
}  // namespace angle
