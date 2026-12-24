#include "camera.h"

#include <algorithm>
#include <cmath>

camera::camera()
{
    updateViewMatrix();
    updateProjMatrix();
}

const XMFLOAT4X4A &camera::getViewMatrix() const
{
    return viewMatrix;
}

const XMFLOAT4X4A &camera::getProjMatrix() const
{
    return projMatrix;
}

const XMFLOAT4X4A &camera::getProjViewMatrix() const
{
    return pvMatrix;
}

const XMFLOAT3A &camera::getPosition() const
{
    return position;
}

void camera::setPosition(const XMFLOAT3 &newPosition)
{
    position = XMFLOAT3A(newPosition.x, newPosition.y, newPosition.z);
    updateViewMatrix();
}

void camera::setCenter(const XMFLOAT3 &newCenter)
{
    center = XMFLOAT3A(newCenter.x, newCenter.y, newCenter.z);
    updateViewMatrix();
}

void camera::setUpVector(const XMFLOAT3 &newUpVector)
{
    up = XMFLOAT3A(newUpVector.x,newUpVector.y, newUpVector.z);
    updateViewMatrix();
}

void camera::setFov(float newFov)
{
    fov = newFov;
    updateProjMatrix();
}

void camera::setAspect(float newAspect)
{
    if (newAspect <= 0.0f)
        return;
    aspect = newAspect;
    updateProjMatrix();
}

void camera::setZNear(float newZNear)
{
    zNear = newZNear;
    updateProjMatrix();
}

void camera::setZFar(float newZFar)
{
    zFar = newZFar;
    updateProjMatrix();
}

void camera::update(float dt, float mouseDx, float mouseDy)
{
    (void)dt;

    yaw += (mouseDx * sensitivityX);
    pitch = std::clamp(pitch + (mouseDy * sensitivityY), -89.0f, 89.0f);

    const float yawRad = XMConvertToRadians(yaw);
    const float pitchRad = XMConvertToRadians(pitch);
    const float cosPitch = std::cos(pitchRad);

    XMVECTOR direction = XMVectorSet(std::sin(yawRad) * cosPitch, std::sin(pitchRad), std::cos(yawRad) * cosPitch, 0.0f);
    XMStoreFloat3A(&front, XMVector3Normalize(direction));

    // spdlog::warn("P={:.1f}, Y={:.1f}, [{:.1f}, {:.1f}, {:.1f}] ", pitch, yaw, front.x, front.y, front.z);

    updateViewMatrix();
}

void camera::strafeLeft(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    XMVECTOR rightVec = XMVector3Normalize(XMVector3Cross(XMLoadFloat3A(&front), XMLoadFloat3A(&up)));
    posVec = XMVectorMultiplyAdd(rightVec, XMVectorReplicate(-speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
    updateViewMatrix();
}

void camera::strafeRight(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    XMVECTOR rightVec = XMVector3Normalize(XMVector3Cross(XMLoadFloat3A(&front), XMLoadFloat3A(&up)));
    posVec = XMVectorMultiplyAdd(rightVec, XMVectorReplicate(speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
    updateViewMatrix();
}

void camera::moveForward(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    posVec = XMVectorMultiplyAdd(XMLoadFloat3A(&front), XMVectorReplicate(speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
    updateViewMatrix();
}

void camera::moveBackward(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    posVec = XMVectorMultiplyAdd(XMLoadFloat3A(&front), XMVectorReplicate(-speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
    updateViewMatrix();
}

void camera::moveUp(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    posVec = XMVectorMultiplyAdd(XMLoadFloat3A(&up), XMVectorReplicate(speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
	updateViewMatrix();
}

void camera::moveDown(float dt)
{
    XMVECTOR posVec = XMLoadFloat3A(&position);
    posVec = XMVectorMultiplyAdd(XMLoadFloat3A(&up), XMVectorReplicate(-speed * dt), posVec);
    XMStoreFloat3A(&position, posVec);
	updateViewMatrix();
}

void camera::updateViewMatrix()
{
    XMVECTOR eyePos = XMLoadFloat3A(&position);
    XMVECTOR focusPos = XMVectorAdd(eyePos, XMLoadFloat3A(&front));
    XMVECTOR upDir = XMLoadFloat3A(&up);

    XMStoreFloat4x4A(&viewMatrix, XMMatrixLookAtRH(eyePos, focusPos, upDir));
    updatePVMatrix();
}

void camera::updateProjMatrix()
{
    if (aspect <= 0.0f)
        return;

    XMStoreFloat4x4A(&projMatrix, XMMatrixPerspectiveFovRH(XMConvertToRadians(fov), aspect, zNear, zFar));
    updatePVMatrix();
}

void camera::updatePVMatrix()
{
    XMMATRIX view = XMLoadFloat4x4A(&viewMatrix);
    XMMATRIX proj = XMLoadFloat4x4A(&projMatrix);
    XMStoreFloat4x4A(&pvMatrix, XMMatrixMultiply(view, proj));
}
