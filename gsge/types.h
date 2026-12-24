#pragma once

#include <DirectXMath.h>

struct UniformBufferObject
{
    DirectX::XMFLOAT4X4A model{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT4X4A view{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT4X4A proj{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT4X4A normal{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT3A lightPos{12.0f, -2.2f, -2.0f};
    DirectX::XMFLOAT3A viewPos{0.0f, 0.0f, 0.0f};
};

static_assert(offsetof(UniformBufferObject, model) == 0);
static_assert(offsetof(UniformBufferObject, view) == 64);
static_assert(offsetof(UniformBufferObject, proj) == 128);
static_assert(offsetof(UniformBufferObject, normal) == 192);
static_assert(offsetof(UniformBufferObject, lightPos) == 256);
static_assert(offsetof(UniformBufferObject, viewPos) == 272);
static_assert(sizeof(UniformBufferObject) == 288);