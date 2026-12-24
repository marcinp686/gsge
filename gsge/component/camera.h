#pragma once

#pragma warning(suppress : 4275 6285 26498 26451 26800)
#include <spdlog/spdlog.h>

#include <DirectXMath.h>
/**
 * \brief Simple class for a camera.
 */
using namespace DirectX;
class camera
{
  public:
    camera();

    const XMFLOAT4X4A &getViewMatrix() const;
    const XMFLOAT4X4A &getProjMatrix() const;
    const XMFLOAT4X4A &getProjViewMatrix() const;
    const XMFLOAT3A &getPosition() const;

    void setPosition(const XMFLOAT3 &newPosition);
    void setCenter(const XMFLOAT3 &newCenter);           //!< Set point in space for the camera to look at
    void setUpVector(const XMFLOAT3 &newUpVector);       //!< Set up vector for the camera
    void setFov(float newFov);                           //!< Set field of view for the camera
    void setAspect(float newAspect);                     //!< Set aspect ratio for the camera
    void setZNear(float newZNear);                       //!< Set near clipping plane for the camera
    void setZFar(float newZFar);                         //!< Set far clipping plane for the camera
    void update(float dt, float mouseDx, float mouseDy); //!< Update camera position and orientation
    void strafeLeft(float dt);                           //!< Move camera to the left
    void strafeRight(float dt);                          //!< Move camera to the right
    void moveForward(float dt);                          //!< Move camera forward
    void moveBackward(float dt);                         //!< Move camera backward
    void moveUp(float dt);                               //!< Move camera up
    void moveDown(float dt);                             //!< Move camera down

  private:
    // Data to calculate view matrix
    XMFLOAT3A position{0.0f, 0.0f, 0.0f};
    XMFLOAT3A center{0.0f, 0.0f, 0.0f};
    XMFLOAT3A up{0.0f, 1.0f, 0.0f};

    // Data to calculate projection matrix
    float fov{60.f};    //!< Field of view in degrees
    float aspect{1.0f}; //!< Aspect ratio of the camera (width/height)
    float zNear{0.1f};  //!< Near clipping plane
    float zFar{150.0f}; //!< Far clipping plane

    // rotation around x (pitch) and y (yaw) axis
    float pitch{0.0f};
    float yaw{0.0f};

    // camera movement
    const float speed{12.0f};
    float sensitivityX{0.1f};
    float sensitivityY{0.1f};

    // camera direction vectors
    XMFLOAT3A front{0.0f, 0.0f, 1.0f};

    // matrices necessary for rendering
    DirectX::XMFLOAT4X4A projMatrix{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT4X4A viewMatrix{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    DirectX::XMFLOAT4X4A pvMatrix{
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };

    // methods for updating projection and view matrices
    void updateViewMatrix();
    void updateProjMatrix();
    void updatePVMatrix();
};
