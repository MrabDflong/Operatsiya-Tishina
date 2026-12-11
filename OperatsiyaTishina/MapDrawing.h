#pragma once

#include "PlottingTool.h"

#include <glad/glad.h>

#include <vector>

class Shader;

// Pencil point expressed in map-local coordinates.
struct PencilPoint {
    float east = 0.0f;
    float north = 0.0f;
};

class MapDrawing {
public:
    explicit MapDrawing(const PlottingSurface& surface);
    ~MapDrawing();

    MapDrawing(const MapDrawing&) = delete;
    MapDrawing& operator=(const MapDrawing&) = delete;

    bool beginStroke(const aiVector3D& worldPoint);
    void addPoint(const aiVector3D& worldPoint);

    void setStraightStrokeEnd(const aiVector3D& worldPoint);

    bool drawArc(
        const aiVector3D& worldCentre,
        float radius,
        float startAngle,
        float sweepAngle
    );

    void previewArc(
        const aiVector3D& worldCentre,
        float radius,
        float startAngle,
        float sweepAngle
    );

    bool commitArcPreview();
    void cancelArcPreview();

    void endStroke();

    bool eraseNearest(
        const aiVector3D& worldPoint,
        float radius = 0.010f
    );

    void undo();
    void clear();

    bool isDrawing() const;

    void draw(const Shader& shader) const;

private:
    using Stroke = std::vector<PencilPoint>;
    using Drawing = std::vector<Stroke>;

    PlottingSurface surface;

    Drawing strokes;
    Drawing arcPreview;

    std::vector<Drawing> undoHistory;

    bool drawing = false;

    GLuint vao = 0;
    GLuint vbo = 0;

    bool toMapPoint(
        const aiVector3D& worldPoint,
        PencilPoint& point
    ) const;

    Drawing buildArc(
        const aiVector3D& worldCentre,
        float radius,
        float startAngle,
        float sweepAngle
    ) const;


    // Record reversible editing operation.
    void saveUndoState();
};
