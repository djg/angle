//
// Copyright 2024 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

#include "test_utils/ANGLETest.h"

#include "test_utils/gl_raii.h"

using namespace angle;

namespace
{

class FramebufferResolveTest : public ANGLETest<>
{
  protected:
    FramebufferResolveTest()
    {
        setWindowWidth(256);
        setWindowHeight(256);
        setConfigRedBits(8);
        setConfigGreenBits(8);
        setConfigBlueBits(8);
        setConfigAlphaBits(8);
    }

    void bindDepthStencilRenderbuffer(GLuint rb)
    {
        if (getClientMajorVersion() < 3)
        {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rb);
        }
        else
        {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER,
                                      rb);
        }
    }

    void bindDepthStencilResolveRenderbuffer(GLuint rb)
    {
        if (getClientMajorVersion() < 3)
        {
            glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                                   GL_RENDERBUFFER, rb);
            glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT,
                                                   GL_RENDERBUFFER, rb);
        }
        else
        {
            glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                                                   GL_RENDERBUFFER, rb);
        }
    }
};

TEST_P(FramebufferResolveTest, Basic)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_framebuffer_multisample"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_WEBKIT_explicit_resolve_target"));

    GLRenderbuffer msaaColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaColorRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveColorRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer drawFB;
    glBindFramebuffer(GL_FRAMEBUFFER, drawFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColorRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                           resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    GLFramebuffer readFB;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFB);
    glFramebufferRenderbuffer(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
}

TEST_P(FramebufferResolveTest, BasicDepth)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_depth_texture"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_framebuffer_multisample"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_WEBKIT_explicit_resolve_target"));

    GLRenderbuffer msaaColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaColorRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer msaaDepthRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaDepthRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_DEPTH_COMPONENT32_OES, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveColorRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveDepthRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveDepthRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT32_OES, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer drawFB;
    glBindFramebuffer(GL_FRAMEBUFFER, drawFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColorRB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msaaDepthRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                           resolveColorRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                                           resolveDepthRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    glClearColor(0, 1, 0, 1);
    glClearDepthf(1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLFramebuffer readFB;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFB);
    glFramebufferRenderbuffer(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              resolveColorRB);
    glFramebufferRenderbuffer(GL_READ_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                              resolveDepthRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
}

TEST_P(FramebufferResolveTest, BasicDepthStencil)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_framebuffer_multisample"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_OES_packed_depth_stencil"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_WEBKIT_explicit_resolve_target"));

    GLRenderbuffer msaaColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaColorRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer msaaDepthStencilRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaDepthStencilRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_DEPTH24_STENCIL8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveColorRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveDepthStencilRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveDepthStencilRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer drawFB;
    glBindFramebuffer(GL_FRAMEBUFFER, drawFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColorRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                           resolveColorRB);
    bindDepthStencilRenderbuffer(msaaDepthStencilRB);
    bindDepthStencilResolveRenderbuffer(resolveDepthStencilRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    glClearColor(0, 1, 0, 1);
    glClearDepthf(1);
    glClearStencil(0x55);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    GLFramebuffer readFB;
    glBindFramebuffer(GL_FRAMEBUFFER, readFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              resolveColorRB);
    bindDepthStencilRenderbuffer(resolveDepthStencilRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
}

TEST_P(FramebufferResolveTest, Discard)
{
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_EXT_discard_framebuffer"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_framebuffer_multisample"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_WEBKIT_explicit_resolve_target"));

    GLRenderbuffer msaaColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaColorRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveColorRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer drawFB;
    glBindFramebuffer(GL_FRAMEBUFFER, drawFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColorRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                           resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    const GLenum discards[] = {GL_COLOR_ATTACHMENT0};
    glDiscardFramebufferEXT(GL_FRAMEBUFFER, 1, discards);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer readFB;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFB);
    glFramebufferRenderbuffer(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
}

TEST_P(FramebufferResolveTest, Invalidate)
{
    ANGLE_SKIP_TEST_IF(getClientMajorVersion() < 3);  // ES 3 only
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_ANGLE_framebuffer_multisample"));
    ANGLE_SKIP_TEST_IF(!IsGLExtensionEnabled("GL_WEBKIT_explicit_resolve_target"));

    GLRenderbuffer msaaColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, msaaColorRB);
    glRenderbufferStorageMultisampleANGLE(GL_RENDERBUFFER, 4, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLRenderbuffer resolveColorRB;
    glBindRenderbuffer(GL_RENDERBUFFER, resolveColorRB);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, 32, 32);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer drawFB;
    glBindFramebuffer(GL_FRAMEBUFFER, drawFB);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msaaColorRB);
    glFramebufferResolveRenderbufferWEBKIT(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                           resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    const GLenum discards[] = {GL_COLOR_ATTACHMENT0};
    glInvalidateFramebuffer(GL_DRAW_FRAMEBUFFER, 1, discards);
    EXPECT_GL_NO_ERROR();

    GLFramebuffer readFB;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, readFB);
    glFramebufferRenderbuffer(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                              resolveColorRB);
    EXPECT_GLENUM_EQ(GL_FRAMEBUFFER_COMPLETE, glCheckFramebufferStatus(GL_FRAMEBUFFER));

    EXPECT_PIXEL_COLOR_EQ(0, 0, GLColor::green);
}

GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(FramebufferResolveTest);
ANGLE_INSTANTIATE_TEST(FramebufferResolveTest, ES2_METAL(), ES3_METAL());

}  // namespace
