#include "Camera.h"

#include <assimp/vector3.inl>

#include <assimp/matrix4x4.inl>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

namespace {
	float dot(const aiVector3D& a, const aiVector3D& b) {
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}

	// Measured from corners of Plotting_Map.
	const aiVector3D mapNormal(-0.120396f, 0.870356f, 0.477479f);
	const aiVector3D mapNorth(0.212799f, 0.492424f, -0.843941f);
	const aiVector3D mapEast(0.969650f, 0.0f, 0.244496f);

	constexpr float mapWidth = 1.15200f;
	constexpr float mapHeight = 0.88560f;
	constexpr float mapFovDegrees = 45.0f;
	constexpr float pi = 3.14159265359f;

	constexpr float playerRadius = 0.25f;

	constexpr float leftWallX = -2.90f;
	constexpr float rightWallX = 2.90f;

	constexpr float deskBoundaryZ = -0.65f;
	constexpr float rearBoundaryZ = 2.30f;
}

void Camera::updateMapFocus() {
	// Pan parallel to paper.
	focusTarget = mapCentre + mapEast * mapPanX + mapNorth * mapPanY;
	focusEye = focusTarget + mapNormal * mapDistance;
}

void Camera::update(GLFWwindow* window, float deltaTime) {
	// Avoid unusually large movements after a pause.
	float dt = std::min(deltaTime, 0.05f);

	// F1 toggles between seated and debug orbit modes.
	bool f1Pressed =
		glfwGetKey(window, GLFW_KEY_F1) == GLFW_PRESS;

	if (f1Pressed && !previousF1) {
		debugOrbit = !debugOrbit;

		// Reset focus when switching camera modes.
		focusActive = false;
		focusBlend = 0.0f;
		switchingFocus = false;
		returnToRadioPending = false;
	}

	previousF1 = f1Pressed;


	// F3 enables unrestricted testing movement.
	bool f3Pressed = glfwGetKey(window, GLFW_KEY_F3) == GLFW_PRESS;

	if (!debugOrbit && !focusActive && focusBlend == 0.0f) {

		if (f3Pressed && !previousF3) {
			freeMovement = !freeMovement;
		}
	}

	previousF3 = f3Pressed;



	// Animate towards or away from the focused camera.
	constexpr float transitionDuration = 0.45f;

	if (focusActive) {
		focusBlend += dt / transitionDuration;
	}
	else {
		focusBlend -= dt / transitionDuration;
	}

	focusBlend = std::clamp(focusBlend, 0.0f, 1.0f);

	if (switchingFocus && focusBlend >= 1.0f) {
		switchingFocus = false;
	}

	if (returnToRadioPending && focusActive && focusBlend >= 1.0f) {

		returnToRadioPending = false;

		focusOn(radioHomeTarget, FocusTarget::Radio);
	}


	// Read mouse movement.
	const bool captureCursor =
		!debugOrbit &&
		!focusActive &&
		focusBlend == 0.0f &&
		glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT)
		== GLFW_PRESS;

	const int desiredCursorMode = captureCursor ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL;

	if (glfwGetInputMode(window, GLFW_CURSOR) != desiredCursorMode) {

		glfwSetInputMode(
			window,
			GLFW_CURSOR,
			desiredCursorMode
		);

		mouseInitialised = false;
	}

	// Read mouse movement.
	double mouseX = 0.0;
	double mouseY = 0.0;

	glfwGetCursorPos(window, &mouseX, &mouseY);

	if (!mouseInitialised) {
		previousMouseX = mouseX;
		previousMouseY = mouseY;
		mouseInitialised = true;
	}

	if (debugOrbit) {
		// Rotate debug camera around the room.
		if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
			orbitAngle -= dt;
		}

		if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
			orbitAngle += dt;
		}

		if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
			orbitPitch += dt;
		}

		if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
			orbitPitch -= dt;
		}

		orbitPitch = std::clamp(orbitPitch, -1.5f, 1.5f);


	}
	else if (focusBlend == 0.0f) {
		// Hold right mouse button to look around.
		if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT)
			== GLFW_PRESS) {

			float deltaX = static_cast<float>(
				mouseX - previousMouseX
				);

			float deltaY = static_cast<float>(
				mouseY - previousMouseY
				);

			seatedYaw += deltaX * 0.004f;
			seatedPitch -= deltaY * 0.004f;
		}


		// Read horizontal movement input.
		float moveForward = 0.0f;
		float moveRight = 0.0f;

		if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
			moveForward += 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
			moveForward -= 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
			moveRight += 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
			moveRight -= 1.0f;
		}

		seatedYaw = std::remainder(seatedYaw, 2.0f * pi);

		seatedPitch = std::clamp(
			seatedPitch,
			-1.45f,
			1.45f
		);

		const float speed = 1.2f * dt;

		float movementLength = std::hypot(
			moveForward,
			moveRight
		);

		if (movementLength > 0.0f) {

			moveForward /= movementLength;
			moveRight /= movementLength;

			const aiVector3D forward(std::sin(seatedYaw), 0.0f, -std::cos(seatedYaw));

			const aiVector3D right(std::cos(seatedYaw), 0.0f, std::sin(seatedYaw));

			standingPosition += (forward * moveForward + right * moveRight) * speed;
		}

		if (freeMovement) {
			if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
				standingPosition.y -= speed;
			}

			if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
				standingPosition.y += speed;
			}
		}
		else {

			standingPosition.y = standingHeight;

			standingPosition.x = std::clamp(
				standingPosition.x,
				leftWallX + playerRadius,
				rightWallX - playerRadius
			);

			standingPosition.z = std::clamp(
				standingPosition.z,
				deskBoundaryZ + playerRadius,
				rearBoundaryZ - playerRadius
			);
		}
	}


// In map view, middle-drag moves view parallel to paper.
if (!debugOrbit && isFocusedOn(FocusTarget::Map)) {
	int windowWidth = 0;
	int windowHeight = 0;
	glfwGetWindowSize(window, &windowWidth, &windowHeight);

	if (windowWidth > 0 && windowHeight > 0) {
		float viewHeight = 2.0f * mapDistance * std::tan(mapFovDegrees * pi / 360.0f);

		float viewWidth = viewHeight * static_cast<float>(windowWidth) / windowHeight;


		if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS) {

			float deltaX = static_cast<float>(mouseX - previousMouseX);

			float deltaY = static_cast<float>(mouseY - previousMouseY);

			// Dragging right/down moves the map right/down.
			mapPanX -= deltaX * viewWidth / windowWidth;
			mapPanY += deltaY * viewHeight / windowHeight;
		}

		// --------------------------------------------------
		// WASD navigation across the plotting map
		// --------------------------------------------------

		float moveEast = 0.0f;
		float moveNorth = 0.0f;

		if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
			moveNorth += 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
			moveNorth -= 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
			moveEast -= 1.0f;
		}

		if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
			moveEast += 1.0f;
		}

		float movementLength = std::sqrt(moveEast * moveEast + moveNorth * moveNorth);

		if (movementLength > 0.0f) {
			moveEast /= movementLength;
			moveNorth /= movementLength;

			float panSpeed = viewHeight * 0.85f * std::min(dt, 0.05f);

			mapPanX += moveEast * panSpeed;
			mapPanY += moveNorth * panSpeed;
		}

		float maxPanX = std::max(0.0f, (mapWidth - viewWidth) * 0.5f);
		float maxPanY = std::max(0.0f, (mapHeight - viewHeight) * 0.5f);


		mapPanX = std::clamp(mapPanX, -maxPanX, maxPanX);
		mapPanY = std::clamp(mapPanY, -maxPanY, maxPanY);

		updateMapFocus();
	}
}


previousMouseX = mouseX;
previousMouseY = mouseY;
}

void Camera::onScroll(double yOffset) {
	if (debugOrbit) {
		orbitZoom -= static_cast<float>(yOffset) * 0.1f;
		orbitZoom = std::clamp(orbitZoom, 0.3f, 3.0f);
	}
	else if (focusActive && activeFocus == FocusTarget::Map) {
		mapDistance *= std::pow(0.85f, static_cast<float>(yOffset));
		mapDistance = std::clamp(mapDistance, 0.12f, 1.70f);

		updateMapFocus();
	}
	else if (!focusActive && focusBlend == 0.0f) {
		// Seated zoom adjusts FOV, not position.
		seatedFov -= static_cast<float>(yOffset) * 3.0f;
		seatedFov = std::clamp(seatedFov, 30.0f, 75.0f);
	}
}

void Camera::setRadioHome(const aiVector3D& targetPosition) {
	radioHomeTarget = targetPosition;
	radioHomeAvailable = true;
}


bool Camera::goBack() {
	if (!focusActive && focusBlend <= 0.0f) {
		return false;
	}

	focusActive = false;
	returnToRadioPending = false;

	if (switchingFocus) {
		switchingFocus = false;
		focusBlend = 0.0f;
	}

	return true;
}


bool Camera::focusOn(const aiVector3D& targetPosition, FocusTarget target) {
	if (debugOrbit) {
		return false;
	}

	if (focusActive && focusBlend >= 1.0f && activeFocus == target) {

		aiVector3D difference = targetPosition - focusTarget;

		if (dot(difference, difference) < 0.000001f) {
			return false;
		}
	}

	// Wait until existing transition finished.
	if (focusBlend > 0.0f && focusBlend < 1.0f) {
		return false;
	}

	if (focusActive && focusBlend >= 1.0f) {
		previousFocusEye = focusEye;
		previousFocusTarget = focusTarget;
		previousFocusFov = focusFov;

		switchingFocus = true;
		focusBlend = 0.0f;
	}
	else {
		switchingFocus = false;
	}


	focusTarget = targetPosition;

	focusUp = aiVector3D(0.0f, 1.0f, 0.0f);

	switch (target) {
	case FocusTarget::Radio:
		// Wider workstation view. Radio and signal CRT together.
		focusEye = targetPosition + aiVector3D(
			0.0f, 0.10f, 1.60f
		);
		focusFov = 60.0f;
		break;

	case FocusTarget::Monitor:
		// Look directly towards selected CRT display.
		focusEye = targetPosition + aiVector3D(
			0.0f, 0.04f, 0.70f
		);
		focusFov = 40.0f;
		break;

	case FocusTarget::Map:
		// Face map.
		mapCentre = targetPosition;
		mapDistance = 1.20f;
		mapPanX = 0.0f;
		mapPanY = 0.0f;
		focusUp = mapNorth;
		focusFov = mapFovDegrees;
		updateMapFocus();
		break;
	}

	activeFocus = target;
	focusActive = true;
	return true;
}



bool Camera::isFocusedOn(FocusTarget target) const {
	return !debugOrbit &&
		focusActive &&
		focusBlend >= 1.0f &&
		activeFocus == target;
}



aiMatrix4x4 Camera::getViewProjection(
	const aiVector3D& centre,
	float radius,
	int width,
	int height,
	aiVector3D* eyePosition
) const {
	constexpr float pi = 3.14159265359f;

	// Transition between seated and focused FOV.
	float t = focusBlend * focusBlend * (3.0f - 2.0f * focusBlend);

	float startingFov = switchingFocus ? previousFocusFov : seatedFov;

	float fovDegrees = debugOrbit ? 55.0f : startingFov + (focusFov - startingFov) * t;

	float fov = fovDegrees * pi / 180.0f;
	float aspect = static_cast<float>(width) / height;
	float f = 1.0f / std::tan(fov * 0.5f);

	const float nearPlane = 0.05f;
	const float farPlane = std::max(100.0f, radius * 10.0f);

	aiMatrix4x4 projection(
		f / aspect, 0, 0, 0,
		0, f, 0, 0,
		0, 0, -(farPlane + nearPlane) / (farPlane - nearPlane),
		-(2.0f * farPlane * nearPlane) / (farPlane - nearPlane),
		0, 0, -1, 0
	);

	aiVector3D eye;
	aiVector3D target;

	if (debugOrbit) {
		// Original orbit-camera behaviour.
		float distance = std::max(radius * 1.9f, 2.0f)
			* orbitZoom;

		eye = aiVector3D(
			centre.x + std::sin(orbitAngle)
			* std::cos(orbitPitch) * distance,
			centre.y + std::sin(orbitPitch) * distance,
			centre.z + std::cos(orbitAngle)
			* std::cos(orbitPitch) * distance
		);

		target = centre;
	}
	else {
		eye = standingPosition;

		// Face back wall and radio equipment.
		aiVector3D direction(
			std::sin(seatedYaw) * std::cos(seatedPitch),
			std::sin(seatedPitch),
			-std::cos(seatedYaw) * std::cos(seatedPitch)
		);

		target = eye + direction;
	}

	if (!debugOrbit && switchingFocus) {
		eye = previousFocusEye;
		target = previousFocusTarget;
	}

	// Blend between seated and focused camera positions.
	if (!debugOrbit && focusBlend > 0.0f) {
		// Slow at start and end.
		float t = focusBlend * focusBlend * (3.0f - 2.0f * focusBlend);

		eye = eye + (focusEye - eye) * t;
		target = target + (focusTarget - target) * t;
	}

	// Calculate view matrix.
	aiVector3D forward = target - eye;
	forward.Normalize();

	// Only focused map rotates to align with north edge of paper.
	aiVector3D referenceUp(0.0f, 1.0f, 0.0f);

	if (!debugOrbit && focusBlend > 0.0f) {
		referenceUp += (focusUp - referenceUp) * t;
		referenceUp.Normalize();
	}

	aiVector3D right = forward ^ referenceUp;
	right.Normalize();

	aiVector3D up = right ^ forward;
	up.Normalize();

	aiMatrix4x4 view(
		right.x, right.y, right.z, -dot(right, eye),
		up.x, up.y, up.z, -dot(up, eye),
		-forward.x, -forward.y, -forward.z, dot(forward, eye),
		0, 0, 0, 1
	);

	if (eyePosition != nullptr) {
		*eyePosition = eye;
	}

	return projection * view;
}


CameraRay Camera::getMouseRay(
	const aiVector3D& centre,
	float radius,
	int framebufferWidth,
	int framebufferHeight,
	int windowWidth,
	int windowHeight,
	double mouseX,
	double mouseY
) const {
	// Convert mouse position into OpenGL clip-space coordinates.
	float x = 2.0f * static_cast<float>(mouseX / windowWidth) - 1.0f;
	float y = 1.0f - 2.0f * static_cast<float>(mouseY / windowHeight);

	// Reverse view-projection transformation.
	aiMatrix4x4 inverse = getViewProjection(
		centre,
		radius,
		framebufferWidth,
		framebufferHeight
	);

	inverse.Inverse();

	// Convert a clip-space point into world coordinates.
	auto unproject = [&](float z) {
		float worldX = inverse.a1 * x + inverse.a2 * y
			+ inverse.a3 * z + inverse.a4;

		float worldY = inverse.b1 * x + inverse.b2 * y
			+ inverse.b3 * z + inverse.b4;

		float worldZ = inverse.c1 * x + inverse.c2 * y
			+ inverse.c3 * z + inverse.c4;

		float worldW = inverse.d1 * x + inverse.d2 * y
			+ inverse.d3 * z + inverse.d4;

		return aiVector3D(
			worldX / worldW,
			worldY / worldW,
			worldZ / worldW
		);
		};

	aiVector3D nearPoint = unproject(-1.0f);
	aiVector3D farPoint = unproject(1.0f);

	aiVector3D direction = farPoint - nearPoint;
	direction.Normalize();

	return { nearPoint, direction };
}


