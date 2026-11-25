#pragma once

#include <assimp/matrix4x4.h>
#include <assimp/vector3.h>

struct GLFWwindow;

enum class FocusTarget {
    Radio,
    Monitor,
    Map
};


struct CameraRay {
    aiVector3D origin;
    aiVector3D direction;
};


class Camera {
public:
    void update(GLFWwindow* window, float deltaTime);
    void onScroll(double yOffset);

    // Begin smooth transition towards selected equipment.
    bool focusOn(
        const aiVector3D& targetPosition,
        FocusTarget target
    );

    // Check whether camera is fully focused on an object.
    bool isFocusedOn(FocusTarget target) const;

    aiMatrix4x4 getViewProjection(
        const aiVector3D& centre,
        float radius,
        int width,
        int height
    ) const;

    CameraRay getMouseRay(
        const aiVector3D& centre,
        float radius,
        int framebufferWidth,
        int framebufferHeight,
        int windowWidth,
        int windowHeight,
        double mouseX,
        double mouseY
    ) const;

private:
    // Start from the operator's seated viewpoint.
    bool debugOrbit = false;
    bool previousF1 = false;
    bool mouseInitialised = false;

    double previousMouseX = 0.0;
    double previousMouseY = 0.0;

    // Debug orbit camera.
    float orbitAngle = 0.0f;
    float orbitPitch = 0.25f;
    float orbitZoom = 1.0f;

    // Seated camera orientation.
    float seatedYaw = 0.0f;
    float seatedPitch = 0.0f;
    float seatedFov = 55.0f;

    // Temporary offsets for calibrating the seating position.
    float seatX = 0.0f;
    float seatY = 0.0f;
    float seatZ = 0.0f;

    // Focused camera state.
    bool focusActive = false;
    bool previousEscape = false;

    float focusBlend = 0.0f;

    aiVector3D focusEye;
    aiVector3D focusTarget;

    FocusTarget activeFocus = FocusTarget::Radio;

    float focusFov = 45.0f;
};
