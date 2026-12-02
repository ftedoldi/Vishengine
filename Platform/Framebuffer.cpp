#include "Framebuffer.h"

#include "Core/Log.h"

#include <glad/gl.h>

#include <cassert>
#include <utility>

namespace {
GLenum _glInternalFormat(const AttachmentFormat format) {
    switch (format) {
        case AttachmentFormat::RGB8:            return GL_RGB8;
        case AttachmentFormat::RGBA8:           return GL_RGBA8;
        case AttachmentFormat::Depth24Stencil8: return GL_DEPTH24_STENCIL8;
        case AttachmentFormat::Depth32F:        return GL_DEPTH_COMPONENT32F;
    }
    assert(false);
    return 0;
}

GLenum _glFilter(const TextureFilter filter) {
    return filter == TextureFilter::Nearest ? GL_NEAREST : GL_LINEAR;
}

GLenum _glWrap(const TextureWrap wrap) {
    switch (wrap) {
        case TextureWrap::Repeat:        return GL_REPEAT;
        case TextureWrap::ClampToEdge:   return GL_CLAMP_TO_EDGE;
        case TextureWrap::ClampToBorder: return GL_CLAMP_TO_BORDER;
    }
    assert(false);
    return 0;
}

bool _isDepthFormat(const AttachmentFormat format) {
    return format == AttachmentFormat::Depth24Stencil8 ||
           format == AttachmentFormat::Depth32F;
}

GLenum _depthAttachmentPoint(const AttachmentFormat format) {
    return format == AttachmentFormat::Depth24Stencil8
               ? GL_DEPTH_STENCIL_ATTACHMENT
               : GL_DEPTH_ATTACHMENT;
}

uint32_t _createTextureAttachment(const AttachmentSpec& spec, const int32_t width, const int32_t height) {
    uint32_t id{};
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    glTextureStorage2D(id, 1, _glInternalFormat(spec.Format), width, height);
    glTextureParameteri(id, GL_TEXTURE_MIN_FILTER, _glFilter(spec.MinFilter));
    glTextureParameteri(id, GL_TEXTURE_MAG_FILTER, _glFilter(spec.MagFilter));
    glTextureParameteri(id, GL_TEXTURE_WRAP_S, _glWrap(spec.WrapS));
    glTextureParameteri(id, GL_TEXTURE_WRAP_T, _glWrap(spec.WrapT));
    return id;
}

uint32_t _createRenderbufferAttachment(const AttachmentSpec& spec, const int32_t width, const int32_t height) {
    uint32_t id{};
    glCreateRenderbuffers(1, &id);
    glNamedRenderbufferStorage(id, _glInternalFormat(spec.Format), width, height);
    return id;
}
}

Framebuffer::Framebuffer(FramebufferSpec spec) : _spec{std::move(spec)} {
    _createAttachments();
}

Framebuffer::~Framebuffer() {
    _destroyAttachments();
}

void Framebuffer::BindWithoutClearing() const {
    glViewport(_spec.ViewportX, _spec.ViewportY, _spec.Width, _spec.Height);
    glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
    glEnable(GL_DEPTH_TEST);
}

void Framebuffer::Bind() const {
    BindWithoutClearing();

    GLbitfield clearMask{0};
    if (!_spec.ColorAttachments.empty()) {
        glClearColor(_spec.ClearColor.r, _spec.ClearColor.g, _spec.ClearColor.b, _spec.ClearColor.a);
        clearMask |= GL_COLOR_BUFFER_BIT;
    }
    if (_spec.DepthAttachment.has_value()) {
        clearMask |= GL_DEPTH_BUFFER_BIT;
    }
    if (clearMask != 0) {
        glClear(clearMask);
    }
}

uint32_t Framebuffer::GetColorAttachmentID(const size_t index) const {
    assert(index < _colorAttachments.size());
    return _colorAttachments[index];
}

uint32_t Framebuffer::GetDepthAttachmentID() const {
    return _depthAttachment;
}

void Framebuffer::Resize(const int32_t width, const int32_t height) {
    if (!_spec.ResizableWithViewport) return;
    if (width <= 0 || height <= 0) return;
    if (width == _spec.Width && height == _spec.Height) return;

    _spec.Width = width;
    _spec.Height = height;

    _destroyAttachments();
    _createAttachments();
}

void Framebuffer::PresentToWindow(const int32_t windowWidth, const int32_t windowHeight) const {
    glBlitNamedFramebuffer(_framebuffer, 0, 0, 0, _spec.Width, _spec.Height, 0, 0, windowWidth, windowHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR);
}

void Framebuffer::_createAttachments() {
    glCreateFramebuffers(1, &_framebuffer);

    _colorAttachments.reserve(_spec.ColorAttachments.size());
    for (size_t i{0}; i < _spec.ColorAttachments.size(); ++i) {
        const auto& colorSpec{_spec.ColorAttachments[i]};
        assert(!_isDepthFormat(colorSpec.Format));

        const auto attachmentPoint{static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + i)};
        uint32_t id{};
        if (colorSpec.Storage == AttachmentStorage::Texture) {
            id = _createTextureAttachment(colorSpec, _spec.Width, _spec.Height);
            glNamedFramebufferTexture(_framebuffer, attachmentPoint, id, 0);
        } else {
            id = _createRenderbufferAttachment(colorSpec, _spec.Width, _spec.Height);
            glNamedFramebufferRenderbuffer(_framebuffer, attachmentPoint, GL_RENDERBUFFER, id);
        }
        _colorAttachments.push_back(id);
    }

    if (_spec.DepthAttachment.has_value()) {
        const auto& depthSpec{*_spec.DepthAttachment};
        assert(_isDepthFormat(depthSpec.Format));

        const auto attachmentPoint{_depthAttachmentPoint(depthSpec.Format)};
        if (depthSpec.Storage == AttachmentStorage::Texture) {
            _depthAttachment = _createTextureAttachment(depthSpec, _spec.Width, _spec.Height);
            glNamedFramebufferTexture(_framebuffer, attachmentPoint, _depthAttachment, 0);
        } else {
            _depthAttachment = _createRenderbufferAttachment(depthSpec, _spec.Width, _spec.Height);
            glNamedFramebufferRenderbuffer(_framebuffer, attachmentPoint, GL_RENDERBUFFER, _depthAttachment);
        }
    }

    if (_spec.ColorAttachments.empty()) {
        glNamedFramebufferDrawBuffer(_framebuffer, GL_NONE);
        glNamedFramebufferReadBuffer(_framebuffer, GL_NONE);
    }

    // Not an assert: whether a combination of attachments is supported depends on the driver, not on a bug of ours.
    // Not an exception either: a framebuffer is also created again when the viewport is resized, during the frame.
    const auto status{glCheckNamedFramebufferStatus(_framebuffer, GL_FRAMEBUFFER)};
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        Log::Error("Framebuffer {}x{} is not complete (status 0x{:X}): nothing will be drawn into it.", _spec.Width, _spec.Height, status);
    }
}

void Framebuffer::_destroyAttachments() {
    for (size_t i{0}; i < _colorAttachments.size(); ++i) {
        if (_spec.ColorAttachments[i].Storage == AttachmentStorage::Texture) {
            glDeleteTextures(1, &_colorAttachments[i]);
        } else {
            glDeleteRenderbuffers(1, &_colorAttachments[i]);
        }
    }
    _colorAttachments.clear();

    if (_spec.DepthAttachment.has_value() && _depthAttachment != 0) {
        if (_spec.DepthAttachment->Storage == AttachmentStorage::Texture) {
            glDeleteTextures(1, &_depthAttachment);
        } else {
            glDeleteRenderbuffers(1, &_depthAttachment);
        }
        _depthAttachment = 0;
    }

    if (_framebuffer != 0) {
        glDeleteFramebuffers(1, &_framebuffer);
        _framebuffer = 0;
    }
}