#pragma once
#include <DirectXMath.h>

namespace component
{
struct alignas(32) material
{
    DirectX::XMFLOAT4A color{1.0f, 1.0f, 1.0f, 1.0f};
};
} // namespace component
