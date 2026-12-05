#include "PlottingTool.h"

#include "Model.h"
#include "Shader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

PlottingTool::PlottingTool(
    Model& model,
    const PlottingSurface& surface,
    const ToolFootprint& footprint,
    float scale,
    float startingEast,
    float startingNorth
)
    : model(model),
    surface(surface),
    footprint(footprint),
    scale(scale),
    east(startingEast),
    north(startingNorth) {
    updateTransform();
}

float PlottingTool::dot(
    const aiVector3D& a,
    const aiVector3D& b
) const {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

bool PlottingTool::contains(
    const aiVector3D& mapPoint,
    float margin
) const {
    aiVector3D offset = mapPoint - surface.centre;

    float mouseEast = dot(offset, surface.east);
    float mouseNorth = dot(offset, surface.north);

    float deltaEast = mouseEast - east;
    float deltaNorth = mouseNorth - north;

    float c = std::cos(angle);
    float s = std::sin(angle);

    float localX = (deltaEast * c + deltaNorth * s) / scale;

    float localZ = (deltaEast * s - deltaNorth * c) / scale;

    float localMargin = margin / scale;

    return
        localX >= footprint.minX - localMargin &&
        localX <= footprint.maxX + localMargin &&
        localZ >= footprint.minZ - localMargin &&
        localZ <= footprint.maxZ + localMargin;
}


bool PlottingTool::findNearestLongEdge(const aiVector3D& mapPoint, float& edgeLocalZ, float tolerance) const {
    aiVector3D offset = mapPoint - surface.centre;

    float mouseEast = dot(offset, surface.east);
    float mouseNorth = dot(offset, surface.north);

    float deltaEast = mouseEast - east;
    float deltaNorth = mouseNorth - north;

    float c = std::cos(angle);
    float s = std::sin(angle);

    float localX = (deltaEast * c + deltaNorth * s) / scale;

    float localZ = (deltaEast * s - deltaNorth * c) / scale;

    float localTolerance = tolerance / scale;

    if (localX < footprint.minX - localTolerance ||
        localX > footprint.maxX + localTolerance) {
        return false;
    }

    float distanceToMinimum = std::abs(localZ - footprint.minZ);

    float distanceToMaximum = std::abs(localZ - footprint.maxZ);

    if (distanceToMinimum <= distanceToMaximum) {
        edgeLocalZ = footprint.minZ;

        return distanceToMinimum <= localTolerance;
    }

    edgeLocalZ = footprint.maxZ;

    return distanceToMaximum <= localTolerance;
}

aiVector3D PlottingTool::projectOntoLongEdge(const aiVector3D& mapPoint, float edgeLocalZ) const {
    aiVector3D offset = mapPoint - surface.centre;

    float mouseEast = dot(offset, surface.east);
    float mouseNorth = dot(offset, surface.north);

    float deltaEast = mouseEast - east;
    float deltaNorth = mouseNorth - north;

    float c = std::cos(angle);
    float s = std::sin(angle);


    float localX = (deltaEast * c + deltaNorth * s) / scale;

    localX = std::clamp(
        localX,
        footprint.minX,
        footprint.maxX
    );


    constexpr float clearance = 0.00075f;

    float localZ = edgeLocalZ;

    if (edgeLocalZ <= (footprint.minZ + footprint.maxZ) * 0.5f) {
        localZ -= clearance / scale;
    }
    else {
        localZ += clearance / scale;
    }


    float projectedEast = east + scale * (localX * c + localZ * s);

    float projectedNorth = north + scale * (localX * s - localZ * c);


    return
        surface.centre +
        surface.east * projectedEast +
        surface.north * projectedNorth;
}




bool PlottingTool::snapToGraduatedArc(const aiVector3D& mapPoint, aiVector3D& snappedPoint, float radiusLocal, float tolerance) const {
    aiVector3D offset = mapPoint - surface.centre;

    float mouseEast = dot(offset, surface.east);
    float mouseNorth = dot(offset, surface.north);

    float deltaEast = mouseEast - east;
    float deltaNorth = mouseNorth - north;

    float c = std::cos(angle);
    float s = std::sin(angle);


    float localX = (deltaEast * c + deltaNorth * s) / scale;

    float localZ = (deltaEast * s - deltaNorth * c) / scale;


    if (localZ > 0.0f) {
        return false;
    }

    float distanceFromCentre = std::sqrt(
        localX * localX + localZ * localZ
    );

    float localTolerance = tolerance / scale;


    if (std::abs(distanceFromCentre - radiusLocal) > localTolerance) {
        return false;
    }

    float cursorAngle = std::atan2(localX, -localZ);

    constexpr float pi = 3.14159265358979323846f;
    constexpr float halfDegree = pi / 360.0f;

    float snappedAngle = std::round(cursorAngle / halfDegree) * halfDegree;


    constexpr float clearance = 0.0015f;

    float markRadius = radiusLocal + clearance / scale;

    float markLocalX = std::sin(snappedAngle) * markRadius;

    float markLocalZ = -std::cos(snappedAngle) * markRadius;

    float markEast = east + scale * (markLocalX * c + markLocalZ * s);

    float markNorth = north + scale * (markLocalX * s - markLocalZ * c);

    snappedPoint = surface.centre + surface.east * markEast + surface.north * markNorth;

    return true;
}




void PlottingTool::beginDrag(const aiVector3D& mapPoint) {
    aiVector3D offset = mapPoint - surface.centre;

    grabEast = dot(offset, surface.east) - east;
    grabNorth = dot(offset, surface.north) - north;

    dragging = true;
}

void PlottingTool::dragTo(const aiVector3D& mapPoint) {
    if (!dragging) {
        return;
    }

    aiVector3D offset = mapPoint - surface.centre;

    east = dot(offset, surface.east) - grabEast;
    north = dot(offset, surface.north) - grabNorth;

    updateTransform();
}

void PlottingTool::placeLocalPointAt(
    const aiVector3D& mapPoint,
    float localX,
    float localZ
) {
    aiVector3D offset = mapPoint - surface.centre;

    float desiredEast = dot(offset, surface.east);
    float desiredNorth = dot(offset, surface.north);

    float c = std::cos(angle);
    float s = std::sin(angle);

    float pointEast = scale * (localX * c + localZ * s);

    float pointNorth = scale * (localX * s - localZ * c);

    east = desiredEast - pointEast;
    north = desiredNorth - pointNorth;

    updateTransform();
}

void PlottingTool::stopDrag() {
    dragging = false;
}

bool PlottingTool::isDragging() const {
    return dragging;
}


void PlottingTool::setRotationPivot(float localX, float localZ) {
    rotationPivotX = localX;
    rotationPivotZ = localZ;
}

void PlottingTool::setAngleAroundPivot(float newAngle) {

    float oldC = std::cos(angle);
    float oldS = std::sin(angle);

    float fixedEast = east + scale * (rotationPivotX * oldC + rotationPivotZ * oldS);

    float fixedNorth = north + scale * (rotationPivotX * oldS - rotationPivotZ * oldC);


    angle = newAngle;

    float c = std::cos(angle);
    float s = std::sin(angle);

    east = fixedEast - scale * (rotationPivotX * c + rotationPivotZ * s);

    north = fixedNorth - scale * (rotationPivotX * s -rotationPivotZ * c);

    updateTransform();
}

void PlottingTool::rotate(float radians) {
    setAngleAroundPivot(angle + radians);
}

void PlottingTool::rotateQuarterTurn(int direction) {
    constexpr float quarterTurn = 1.57079632679f;

    float newAngle =
        (std::round(angle / quarterTurn) + direction) *
        quarterTurn;

    setAngleAroundPivot(newAngle);
}

void PlottingTool::resetOrientation() {
    setAngleAroundPivot(0.0f);
}


void PlottingTool::constrainToMap() {
    float c = std::cos(angle);
    float s = std::sin(angle);

    const std::array<std::array<float, 2>, 4> corners{ {
        {{footprint.minX, footprint.minZ}},
        {{footprint.minX, footprint.maxZ}},
        {{footprint.maxX, footprint.minZ}},
        {{footprint.maxX, footprint.maxZ}}
    } };

    float minEast = std::numeric_limits<float>::max();
    float maxEast = -std::numeric_limits<float>::max();

    float minNorth = std::numeric_limits<float>::max();
    float maxNorth = -std::numeric_limits<float>::max();

    for (const auto& corner : corners) {
        float x = corner[0] * scale;
        float z = corner[1] * scale;

        float cornerEast = x * c + z * s;
        float cornerNorth = x * s - z * c;

        minEast = (std::min)(minEast, cornerEast);
        maxEast = (std::max)(maxEast, cornerEast);

        minNorth = (std::min)(minNorth, cornerNorth);
        maxNorth = (std::max)(maxNorth, cornerNorth);
    }

    constexpr float border = 0.006f;

    float eastMinimum = -surface.width * 0.5f + border - minEast;

    float eastMaximum = surface.width * 0.5f - border - maxEast;

    float northMinimum = -surface.height * 0.5f + border - minNorth;

    float northMaximum = surface.height * 0.5f - border - maxNorth;

    if (eastMinimum <= eastMaximum) {
        east = std::clamp(east, eastMinimum, eastMaximum);
    }

    if (northMinimum <= northMaximum) {
        north = std::clamp(north, northMinimum, northMaximum);
    }
}

void PlottingTool::updateTransform() {
    constrainToMap();

    float c = std::cos(angle);
    float s = std::sin(angle);

    aiVector3D axisX =
        surface.east * c +
        surface.north * s;

    aiVector3D axisZ =
        surface.east * s -
        surface.north * c;

    aiVector3D position =
        surface.centre +
        surface.east * east +
        surface.north * north +
        surface.normal * -0.0021f;

    aiMatrix4x4 transform;

    transform.a1 = axisX.x * scale;
    transform.b1 = axisX.y * scale;
    transform.c1 = axisX.z * scale;

    transform.a2 = surface.normal.x * scale;
    transform.b2 = surface.normal.y * scale;
    transform.c2 = surface.normal.z * scale;

    transform.a3 = axisZ.x * scale;
    transform.b3 = axisZ.y * scale;
    transform.c3 = axisZ.z * scale;

    transform.a4 = position.x;
    transform.b4 = position.y;
    transform.c4 = position.z;

    model.setTransform(transform);
}

void PlottingTool::draw(const Shader& shader) const {
    model.draw(shader);
}
