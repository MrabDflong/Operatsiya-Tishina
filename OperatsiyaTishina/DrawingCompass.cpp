#include "DrawingCompass.h"

#include "Shader.h"

#include <assimp/vector3.inl>
#include <assimp/matrix4x4.inl>

#include <algorithm>
#include <cmath>

namespace {
    constexpr float pi = 3.14159265358979323846f;

    constexpr float originalOpening = 32.0f;

    constexpr float hingeZ = -0.047f;

    const aiVector3D originalNeedleTip(
        -0.03555722f,
        0.005f,
        0.07700276f
    );

    const aiVector3D originalPencilTip(
        0.03555722f,
        0.005f,
        0.07700276f
    );
}

DrawingCompass::DrawingCompass(Model& model, const PlottingSurface& surface, float scale, float startingEast, float startingNorth) :
    model(model), surface(surface), scale(scale), needleEast(startingEast), needleNorth(startingNorth) { 

    updateTransform();
}

void DrawingCompass::setNeedlePosition(float east, float north) {
    constexpr float border = 0.006f;

    needleEast = std::clamp(
        east,
        -surface.width * 0.5f + border,
        surface.width * 0.5f - border
    );

    needleNorth = std::clamp(
        north,
        -surface.height * 0.5f + border,
        surface.height * 0.5f - border
    );

    updateTransform();
}

void DrawingCompass::setOpeningDegrees(float degrees) {
    openingDegrees = std::clamp(
        degrees,
        10.0f,
        130.0f
    );

    updateTransform();
}

void DrawingCompass::setRotationRadians(float radians) {
    rotationRadians = radians;

    updateTransform();
}

void DrawingCompass::rotateQuarterTurn(int direction) {
    constexpr float quarterTurn = pi * 0.5f;

    float newAngle = (std::round(rotationRadians / quarterTurn) + direction) * quarterTurn;

    setRotationRadians(newAngle);
}

float DrawingCompass::getOpeningDegrees() const {
    return openingDegrees;
}

float DrawingCompass::getRotationRadians() const {
    return rotationRadians;
}

float DrawingCompass::getRadius() const {
    return radius;
}

aiVector3D DrawingCompass::getNeedlePosition() const {
    return
        surface.centre +
        surface.east * needleEast +
        surface.north * needleNorth;
}

aiVector3D DrawingCompass::getPencilPosition() const {
    return
        getNeedlePosition() +
        surface.east *
        (radius * std::cos(rotationRadians)) +
        surface.north *
        (radius * std::sin(rotationRadians));
}

aiMatrix4x4 DrawingCompass::hingeRotation(float radians) const {
    float c = std::cos(radians);
    float s = std::sin(radians);

    aiMatrix4x4 transform;

    transform.a1 = c;
    transform.a3 = s;

    transform.c1 = -s;
    transform.c3 = c;

    transform.a4 = -s * hingeZ;
    transform.c4 = hingeZ - c * hingeZ;

    return transform;
}

void DrawingCompass::updateTransform() {
    float halfDifference = (openingDegrees - originalOpening) * pi / 360.0f;

    aiMatrix4x4 needleTransform = hingeRotation(-halfDifference);

    aiMatrix4x4 pencilTransform = hingeRotation(halfDifference);

    model.setMeshGroupTransform(
        "Needle",
        needleTransform
    );

    model.setMeshGroupTransform(
        "Lower pivot leaf",
        needleTransform
    );

    model.setMeshGroupTransform(
        "Graphite",
        pencilTransform
    );

    model.setMeshGroupTransform(
        "Collet",
        pencilTransform
    );

    model.setMeshGroupTransform(
        "Lead",
        pencilTransform
    );

    model.setMeshGroupTransform(
        "Upper pivot leaf",
        pencilTransform
    );

    aiVector3D needleTip = needleTransform * originalNeedleTip;

    aiVector3D pencilTip = pencilTransform * originalPencilTip;

    radius = std::hypot(
        pencilTip.x - needleTip.x,
        pencilTip.y - needleTip.y
    ) * scale;

    float c = std::cos(rotationRadians);
    float s = std::sin(rotationRadians);

    aiVector3D axisX = surface.east * c + surface.north * s;

    aiVector3D flatY = surface.east * s - surface.north * c;

    aiVector3D flatZ = surface.normal * -1.0f;

    constexpr float tiltDegrees = 85.0f;
    const float tiltRadians = tiltDegrees * pi / 180.0f;

    const float tiltCos = std::cos(tiltRadians);
    const float tiltSin = std::sin(tiltRadians);

    aiVector3D axisY = flatY * tiltCos - flatZ * tiltSin;

    aiVector3D axisZ = flatY * tiltSin + flatZ * tiltCos;

    constexpr float clearance = 0.00075f;

    aiVector3D needleWorld = getNeedlePosition() + surface.normal * clearance;

    aiVector3D position =
        needleWorld -
        axisX * (needleTip.x * scale) -
        axisY * (needleTip.y * scale) -
        axisZ * (needleTip.z * scale);

    aiMatrix4x4 transform;

    transform.a1 = axisX.x * scale;
    transform.b1 = axisX.y * scale;
    transform.c1 = axisX.z * scale;

    transform.a2 = axisY.x * scale;
    transform.b2 = axisY.y * scale;
    transform.c2 = axisY.z * scale;

    transform.a3 = axisZ.x * scale;
    transform.b3 = axisZ.y * scale;
    transform.c3 = axisZ.z * scale;

    transform.a4 = position.x;
    transform.b4 = position.y;
    transform.c4 = position.z;

    model.setTransform(transform);
}

void DrawingCompass::draw(const Shader& shader) const {
    model.draw(shader);
}