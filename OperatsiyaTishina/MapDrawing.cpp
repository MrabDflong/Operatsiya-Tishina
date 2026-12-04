#include "MapDrawing.h"

#include "Shader.h"

#include <assimp/vector3.inl>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

MapDrawing::MapDrawing(const PlottingSurface& surface) : surface(surface) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glBufferData(
        GL_ARRAY_BUFFER,
        sizeof(float) * 3,
        nullptr,
        GL_DYNAMIC_DRAW
    );

    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(float) * 3,
        nullptr
    );

    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

MapDrawing::~MapDrawing() {
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
    }

    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
    }
}

bool MapDrawing::toMapPoint(const aiVector3D& worldPoint, PencilPoint& point) const {
    aiVector3D offset = worldPoint - surface.centre;

    point.east =
        offset.x * surface.east.x +
        offset.y * surface.east.y +
        offset.z * surface.east.z;

    point.north =
        offset.x * surface.north.x +
        offset.y * surface.north.y +
        offset.z * surface.north.z;

    constexpr float border = 0.006f;

    return
        point.east >= -surface.width * 0.5f + border &&
        point.east <= surface.width * 0.5f - border &&
        point.north >= -surface.height * 0.5f + border &&
        point.north <= surface.height * 0.5f - border;
}

void MapDrawing::saveUndoState() {
    undoHistory.push_back(strokes);

    constexpr size_t maximumHistory = 30;

    if (undoHistory.size() > maximumHistory) {
        undoHistory.erase(undoHistory.begin());
    }
}

bool MapDrawing::beginStroke(const aiVector3D& worldPoint) {
    PencilPoint point;

    if (!toMapPoint(worldPoint, point)) {
        return false;
    }

    if (drawing) {
        endStroke();
    }

    saveUndoState();

    strokes.emplace_back();
    strokes.back().push_back(point);

    drawing = true;

    return true;
}

void MapDrawing::addPoint(const aiVector3D& worldPoint) {
    if (!drawing || strokes.empty()) {
        return;
    }

    PencilPoint point;

    if (!toMapPoint(worldPoint, point)) {
        return;
    }

    const PencilPoint& previous = strokes.back().back();

    float deltaEast = point.east - previous.east;
    float deltaNorth = point.north - previous.north;

    float distanceSquared =
        deltaEast * deltaEast +
        deltaNorth * deltaNorth;

    constexpr float minimumSpacing = 0.0005f;

    if (distanceSquared <
        minimumSpacing * minimumSpacing) {

        return;
    }

    strokes.back().push_back(point);
}

void MapDrawing::setStraightStrokeEnd(const aiVector3D& worldPoint) {
    if (!drawing || strokes.empty()) {
        return;
    }

    PencilPoint endpoint;

    if (!toMapPoint(worldPoint, endpoint)) {
        return;
    }

    Stroke& stroke = strokes.back();

    if (stroke.empty()) {
        return;
    }

    const PencilPoint& start = stroke.front();

    float deltaEast = endpoint.east - start.east;
    float deltaNorth = endpoint.north - start.north;

    constexpr float minimumLength = 0.00001f;

    if (deltaEast * deltaEast + deltaNorth * deltaNorth < minimumLength * minimumLength) {

        stroke.resize(1);
        return;
    }

    if (stroke.size() == 1) {
        stroke.push_back(endpoint);
    }
    else {

        stroke.resize(2);
        stroke[1] = endpoint;
    }
}

void MapDrawing::endStroke() {
    drawing = false;
}

bool MapDrawing::isDrawing() const {
    return drawing;
}

bool MapDrawing::eraseNearest(
    const aiVector3D& worldPoint,
    float radius
) {
    PencilPoint target;

    if (!toMapPoint(worldPoint, target)) {
        return false;
    }

    size_t nearestStroke = strokes.size();
    float nearestDistanceSquared = radius * radius;

    for (size_t i = 0; i < strokes.size(); ++i) {
        const Stroke& stroke = strokes[i];

        for (size_t j = 0; j < stroke.size(); ++j) {
            const PencilPoint& a = stroke[j];

            const PencilPoint& b =
                stroke[(std::min)(j + 1, stroke.size() - 1)];

            float segmentX = b.east - a.east;
            float segmentY = b.north - a.north;

            float targetX = target.east - a.east;
            float targetY = target.north - a.north;

            float segmentLengthSquared =
                segmentX * segmentX +
                segmentY * segmentY;

            float t = 0.0f;

            if (segmentLengthSquared > 0.00000001f) {
                t = std::clamp(
                    (targetX * segmentX +
                        targetY * segmentY) /
                    segmentLengthSquared,
                    0.0f,
                    1.0f
                );
            }

            float closestX = a.east + segmentX * t;
            float closestY = a.north + segmentY * t;

            float differenceX = target.east - closestX;
            float differenceY = target.north - closestY;

            float distanceSquared =
                differenceX * differenceX +
                differenceY * differenceY;

            if (distanceSquared < nearestDistanceSquared) {
                nearestDistanceSquared = distanceSquared;
                nearestStroke = i;
            }
        }
    }

    if (nearestStroke == strokes.size()) {
        return false;
    }

    saveUndoState();

    strokes.erase(strokes.begin() + nearestStroke);

    return true;
}

void MapDrawing::undo() {
    if (undoHistory.empty()) {
        return;
    }

    drawing = false;

    strokes = std::move(undoHistory.back());
    undoHistory.pop_back();
}

void MapDrawing::clear() {
    if (strokes.empty()) {
        return;
    }

    saveUndoState();

    strokes.clear();
    drawing = false;
}

void MapDrawing::draw(const Shader& shader) const {
    if (strokes.empty()) {
        return;
    }

    shader.use();

    glDepthMask(GL_FALSE);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    glLineWidth(2.0f);
    glPointSize(3.0f);

    for (const Stroke& stroke : strokes) {
        if (stroke.empty()) {
            continue;
        }

        std::vector<float> vertices;
        vertices.reserve(stroke.size() * 3);

        for (const PencilPoint& point : stroke) {
            aiVector3D position =
                surface.centre +
                surface.east * point.east +
                surface.north * point.north +
                surface.normal * 0.00025f;

            vertices.push_back(position.x);
            vertices.push_back(position.y);
            vertices.push_back(position.z);
        }

        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(
                vertices.size() * sizeof(float)
                ),
            vertices.data(),
            GL_DYNAMIC_DRAW
        );

        GLenum primitive = stroke.size() == 1 ? GL_POINTS : GL_LINE_STRIP;

        glDrawArrays(
            primitive,
            0,
            static_cast<GLsizei>(stroke.size())
        );
    }

    glLineWidth(1.0f);
    glPointSize(1.0f);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glDepthMask(GL_TRUE);
}
