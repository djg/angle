//
// Copyright 2019 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// RenderTargetMtl.mm:
//    Implements the class methods for RenderTargetMtl.
//

#include "libANGLE/renderer/metal/RenderTargetMtl.h"

namespace rx
{
RenderTargetMtl::RenderTargetMtl() {}

RenderTargetMtl::~RenderTargetMtl()
{
    reset();
}

void RenderTargetMtl::set(const mtl::TextureRef &texture,
                          const mtl::MipmapNativeLevel &level,
                          uint32_t layer,
                          const mtl::Format &format)
{
    setWithResolveTexture(texture, nullptr, level, layer, format);
}

void RenderTargetMtl::setWithResolveTexture(const mtl::TextureRef &texture,
                                            const mtl::TextureRef &resolveTexture,
                                            const mtl::MipmapNativeLevel &level,
                                            uint32_t layer,
                                            const mtl::Format &format)
{
    ASSERT(texture);
    mTexture        = texture;
    mResolveTexture = resolveTexture;
    mLevelIndex     = level;
    mLayerIndex     = layer;
    mFormat         = format;
}

void RenderTargetMtl::setTexture(const mtl::TextureRef &texture)
{
    mTexture = texture;
}

void RenderTargetMtl::setResolveTexture(const mtl::TextureRef &resolveTexture)
{
    ASSERT(!mTexture.expired());
    mResolveTexture = resolveTexture;
}

void RenderTargetMtl::duplicateFrom(const RenderTargetMtl &src)
{
    setWithResolveTexture(src.getTexture(), src.getResolveTexture(), src.getLevelIndex(),
                          src.getLayerIndex(), src.getFormat());
}

void RenderTargetMtl::reset()
{
    mTexture.reset();
    mResolveTexture.reset();
    mLevelIndex = mtl::kZeroNativeMipLevel;
    mLayerIndex = 0;
    mFormat     = mtl::Format();
}

uint32_t RenderTargetMtl::getRenderSamples() const
{
    mtl::TextureRef tex = getTexture();
    return tex ? tex->samples() : 1;
}

void RenderTargetMtl::toRenderPassAttachmentDesc(mtl::RenderPassAttachmentDesc *rpaDescOut) const
{
    rpaDescOut->texture        = getTexture();
    rpaDescOut->resolveTexture = getResolveTexture();
    rpaDescOut->level          = mLevelIndex;
    rpaDescOut->sliceOrDepth   = mLayerIndex;
    rpaDescOut->blendable      = mFormat.getCaps().blendable;
}

void RenderTargetMtl::toRenderPassResolveAttachmentDesc(
    mtl::RenderPassAttachmentDesc *rpaDescOut) const
{
    ASSERT(!getResolveTexture());
    ASSERT(getRenderSamples() == 1);
    rpaDescOut->resolveTexture      = getTexture();
    rpaDescOut->resolveLevel        = mLevelIndex;
    rpaDescOut->resolveSliceOrDepth = mLayerIndex;
}
}  // namespace rx
