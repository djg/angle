//
// Copyright 2014 The ANGLE Project Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//

// FramebufferAttachment.cpp: the gl::FramebufferAttachment class and its derived classes
// objects and related functionality. [OpenGL ES 2.0.24] section 4.4.3 page 108.

#include "libANGLE/FramebufferAttachment.h"

#include "common/utilities.h"
#include "libANGLE/Config.h"
#include "libANGLE/Context.h"
#include "libANGLE/Renderbuffer.h"
#include "libANGLE/Surface.h"
#include "libANGLE/Texture.h"
#include "libANGLE/formatutils.h"
#include "libANGLE/renderer/FramebufferAttachmentObjectImpl.h"
#include "libANGLE/renderer/FramebufferImpl.h"

namespace gl
{

////// FramebufferAttachment::Target Implementation //////

const GLsizei FramebufferAttachment::kDefaultNumViews             = 1;
const GLint FramebufferAttachment::kDefaultBaseViewIndex          = 0;
const GLint FramebufferAttachment::kDefaultRenderToTextureSamples = 0;

FramebufferAttachment::Target::Target() : mType(GL_NONE), mTextureIndex() {}

FramebufferAttachment::Target::Target(GLenum type, const ImageIndex &imageIndex)
    : mType(type), mTextureIndex(imageIndex)
{}

FramebufferAttachment::Target::Target(const Target &other)
    : mType(other.mType), mTextureIndex(other.mTextureIndex)
{}

FramebufferAttachment::Target &FramebufferAttachment::Target::operator=(const Target &other)
{
    this->mType         = other.mType;
    this->mTextureIndex = other.mTextureIndex;
    return *this;
}

////// FramebufferAttachment Implementation //////

FramebufferAttachment::FramebufferAttachment()
    : mBinding(GL_NONE),
      mResource(nullptr),
      mNumViews(kDefaultNumViews),
      mIsMultiview(false),
      mBaseViewIndex(kDefaultBaseViewIndex),
      mRenderToTextureSamples(kDefaultRenderToTextureSamples)
{}

FramebufferAttachment::FramebufferAttachment(const Context *context,
                                             GLenum type,
                                             GLenum binding,
                                             const ImageIndex &textureIndex,
                                             FramebufferAttachmentObject *resource,
                                             rx::UniqueSerial framebufferSerial)
    : mResource(nullptr)
{
    attach(context, type, binding, textureIndex, resource, gl::FramebufferAttachment::kSlotMain,
           kDefaultNumViews, kDefaultBaseViewIndex, false, kDefaultRenderToTextureSamples,
           framebufferSerial);
}

FramebufferAttachment::FramebufferAttachment(FramebufferAttachment &&other)
    : FramebufferAttachment()
{
    *this = std::move(other);
}

FramebufferAttachment &FramebufferAttachment::operator=(FramebufferAttachment &&other)
{
    std::swap(mBinding, other.mBinding);
    std::swap(mTarget, other.mTarget);
    std::swap(mResource, other.mResource);
    std::swap(mNumViews, other.mNumViews);
    std::swap(mIsMultiview, other.mIsMultiview);
    std::swap(mBaseViewIndex, other.mBaseViewIndex);
    std::swap(mRenderToTextureSamples, other.mRenderToTextureSamples);
    return *this;
}

FramebufferAttachment::~FramebufferAttachment()
{
    ASSERT(!isAttached());
}

void FramebufferAttachment::detach(const Context *context,
                                   int slot,
                                   rx::UniqueSerial framebufferSerial)
{
    switch (slot)
    {
        case kSlotMain:
            mBinding = GL_NONE;
            if (mResource[kSlotMain] != nullptr)
            {
                mResource[kSlotMain]->onDetach(context, framebufferSerial);
                mResource[kSlotMain] = nullptr;
            }
            mNumViews      = kDefaultNumViews;
            mIsMultiview   = false;
            mBaseViewIndex = kDefaultBaseViewIndex;

            // not technically necessary, could omit for performance
            mTarget[kSlotMain] = Target();
            break;

        case kSlotResolve:
            if (mResource[kSlotResolve] != nullptr)
            {
                mResource[kSlotResolve]->onDetach(context, framebufferSerial);
                mResource[kSlotResolve] = nullptr;
            }
            mTarget[kSlotResolve] = Target();
            break;
    }
}

void FramebufferAttachment::attach(const Context *context,
                                   GLenum type,
                                   GLenum binding,
                                   const ImageIndex &textureIndex,
                                   FramebufferAttachmentObject *resource,
                                   int slot,
                                   GLsizei numViews,
                                   GLuint baseViewIndex,
                                   bool isMultiview,
                                   GLsizei samples,
                                   rx::UniqueSerial framebufferSerial)
{
    if (resource == nullptr)
    {
        detach(context, slot, framebufferSerial);
        return;
    }

    mTarget[slot] = Target(type, textureIndex);
    if (slot == kSlotMain)
    {
        mBinding       = binding;
        mNumViews      = numViews;
        mBaseViewIndex = baseViewIndex;
        mIsMultiview   = isMultiview;
        mRenderToTextureSamples =
            type == GL_RENDERBUFFER ? kDefaultRenderToTextureSamples : samples;
    }
    resource->onAttach(context, framebufferSerial);

    if (mResource[slot] != nullptr)
    {
        mResource[slot]->onDetach(context, framebufferSerial);
    }

    mResource[slot] = resource;
}

GLuint FramebufferAttachment::getRedSize() const
{
    return getSize().empty() ? 0 : getFormat().info->redBits;
}

GLuint FramebufferAttachment::getGreenSize() const
{
    return getSize().empty() ? 0 : getFormat().info->greenBits;
}

GLuint FramebufferAttachment::getBlueSize() const
{
    return getSize().empty() ? 0 : getFormat().info->blueBits;
}

GLuint FramebufferAttachment::getAlphaSize() const
{
    return getSize().empty() ? 0 : getFormat().info->alphaBits;
}

GLuint FramebufferAttachment::getDepthSize() const
{
    return getSize().empty() ? 0 : getFormat().info->depthBits;
}

GLuint FramebufferAttachment::getStencilSize() const
{
    return getSize().empty() ? 0 : getFormat().info->stencilBits;
}

GLenum FramebufferAttachment::getComponentType() const
{
    return getFormat().info->componentType;
}

GLenum FramebufferAttachment::getColorEncoding() const
{
    return getFormat().info->colorEncoding;
}

GLuint FramebufferAttachment::id() const
{
    return mResource[kSlotMain]->getId();
}

TextureTarget FramebufferAttachment::cubeMapFace() const
{
    ASSERT(mTarget[kSlotMain].type() == GL_TEXTURE);

    const auto &index = mTarget[kSlotMain].textureIndex();
    return index.getType() == TextureType::CubeMap ? index.getTarget() : TextureTarget::InvalidEnum;
}

GLint FramebufferAttachment::mipLevel() const
{
    ASSERT(type() == GL_TEXTURE);
    return mTarget[kSlotMain].textureIndex().getLevelIndex();
}

GLint FramebufferAttachment::layer() const
{
    ASSERT(type() == GL_TEXTURE);

    const gl::ImageIndex &index = mTarget[kSlotMain].textureIndex();
    return (index.has3DLayer() ? index.getLayerIndex() : 0);
}

bool FramebufferAttachment::isLayered() const
{
    return mTarget[kSlotMain].textureIndex().isLayered();
}

bool FramebufferAttachment::isMultiview() const
{
    return mIsMultiview;
}

GLint FramebufferAttachment::getBaseViewIndex() const
{
    return mBaseViewIndex;
}

bool FramebufferAttachment::isRenderToTexture() const
{
    ASSERT(mRenderToTextureSamples == kDefaultRenderToTextureSamples || type() == GL_TEXTURE);

    if (type() == GL_RENDERBUFFER)
    {
        return getRenderbuffer()->getMultisamplingMode() ==
               MultisamplingMode::MultisampledRenderToTexture;
    }
    return mRenderToTextureSamples != kDefaultRenderToTextureSamples;
}

GLsizei FramebufferAttachment::getRenderToTextureSamples() const
{
    ASSERT(mRenderToTextureSamples == kDefaultRenderToTextureSamples || type() == GL_TEXTURE);

    if (type() == GL_RENDERBUFFER)
    {
        return getRenderbuffer()->getState().getSamples();
    }
    return mRenderToTextureSamples;
}

Texture *FramebufferAttachment::getTexture() const
{
    return rx::GetAs<Texture>(mResource[kSlotMain]);
}

Renderbuffer *FramebufferAttachment::getRenderbuffer() const
{
    return rx::GetAs<Renderbuffer>(mResource[kSlotMain]);
}

const egl::Surface *FramebufferAttachment::getSurface() const
{
    return rx::GetAs<egl::Surface>(mResource[kSlotMain]);
}

FramebufferAttachmentObject *FramebufferAttachment::getResource() const
{
    return mResource[kSlotMain];
}

bool FramebufferAttachment::operator==(const FramebufferAttachment &other) const
{
    if (mResource[kSlotMain] != other.mResource[kSlotMain] ||
        mTarget[kSlotMain].type() != other.mTarget[kSlotMain].type() ||
        mResource[kSlotResolve] != other.mResource[kSlotResolve] ||
        mTarget[kSlotResolve].type() != other.mTarget[kSlotResolve].type() ||
        mNumViews != other.mNumViews || mIsMultiview != other.mIsMultiview ||
        mBaseViewIndex != other.mBaseViewIndex ||
        mRenderToTextureSamples != other.mRenderToTextureSamples)
    {
        return false;
    }

    if ((type(kSlotMain) == GL_TEXTURE &&
         getTextureImageIndex(kSlotMain) != other.getTextureImageIndex(kSlotMain)) ||
        (type(kSlotResolve) == GL_TEXTURE &&
         getTextureImageIndex(kSlotResolve) != other.getTextureImageIndex(kSlotResolve)))
    {
        return false;
    }

    return true;
}

bool FramebufferAttachment::operator!=(const FramebufferAttachment &other) const
{
    return !(*this == other);
}

InitState FramebufferAttachment::initState() const
{
    InitState initState = InitState::Initialized;
    for (int slot = 0; slot < kSlotCount; ++slot)
    {
        if (mResource[slot] && mResource[slot]->initState(mBinding, mTarget[slot].textureIndex()) ==
                                   InitState::MayNeedInit)
        {
            initState = InitState::MayNeedInit;
        }
    }

    return initState;
}

angle::Result FramebufferAttachment::initializeContents(const Context *context) const
{
    ASSERT(mResource[kSlotMain]);
    ANGLE_TRY(mResource[kSlotMain]->initializeContents(context, mBinding,
                                                       mTarget[kSlotMain].textureIndex()));
    if (mResource[kSlotResolve])
    {
        ANGLE_TRY(mResource[kSlotResolve]->initializeContents(
            context, mBinding, mTarget[kSlotResolve].textureIndex()));
    }
    setInitState(InitState::Initialized);
    return angle::Result::Continue;
}

void FramebufferAttachment::setInitState(InitState initState) const
{
    ASSERT(mResource[kSlotMain]);
    mResource[kSlotMain]->setInitState(mBinding, mTarget[kSlotMain].textureIndex(), initState);
    if (mResource[kSlotResolve])
        mResource[kSlotResolve]->setInitState(mBinding, mTarget[kSlotResolve].textureIndex(),
                                              initState);
}

////// FramebufferAttachmentObject Implementation //////

FramebufferAttachmentObject::FramebufferAttachmentObject() {}

FramebufferAttachmentObject::~FramebufferAttachmentObject() {}

angle::Result FramebufferAttachmentObject::getAttachmentRenderTarget(
    const Context *context,
    GLenum binding,
    const ImageIndex &imageIndex,
    GLsizei samples,
    rx::FramebufferAttachmentRenderTarget **rtOut) const
{
    return getAttachmentImpl()->getAttachmentRenderTarget(context, binding, imageIndex, samples,
                                                          rtOut);
}

angle::Result FramebufferAttachmentObject::initializeContents(const Context *context,
                                                              GLenum binding,
                                                              const ImageIndex &imageIndex)
{
    ASSERT(context->isRobustResourceInitEnabled());

    // Because gl::Texture cannot support tracking individual layer dirtiness, we only handle
    // initializing entire mip levels for textures with layers
    if (imageIndex.usesTex3D() && imageIndex.hasLayer())
    {
        // Compute the layer count so we get a correct layer index.
        const gl::Extents &size = getAttachmentSize(imageIndex);

        ImageIndex fullMipIndex = ImageIndex::MakeFromType(
            imageIndex.getType(), imageIndex.getLevelIndex(), ImageIndex::kEntireLevel, size.depth);
        return getAttachmentImpl()->initializeContents(context, binding, fullMipIndex);
    }
    else
    {
        return getAttachmentImpl()->initializeContents(context, binding, imageIndex);
    }
}

}  // namespace gl
