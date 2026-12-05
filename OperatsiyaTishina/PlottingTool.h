#pragma once

#include <assimp/vector3.h>

class Model;
class Shader;

// Position and orientation of plotting paper.
struct PlottingSurface {
    aiVector3D centre;
    aiVector3D east;
    aiVector3D north;
    aiVector3D normal;

    float width = 0.0f;
    float height = 0.0f;
};


struct ToolFootprint {
    float minX = 0.0f;
    float maxX = 0.0f;

    float minZ = 0.0f;
    float maxZ = 0.0f;
};

class PlottingTool {
public:
    PlottingTool(
        Model& model,
        const PlottingSurface& surface,
        const ToolFootprint& footprint,
        float scale,
        float startingEast,
        float startingNorth
    );

    bool contains(
        const aiVector3D& mapPoint,
        float margin = 0.005f
    ) const;

    void beginDrag(const aiVector3D& mapPoint);
    void dragTo(const aiVector3D& mapPoint);
    void stopDrag();

   
    bool findNearestLongEdge(
        const aiVector3D& mapPoint,
        float& edgeLocalZ,
        float tolerance = 0.007f
    ) const;

    bool snapToGraduatedArc(
        const aiVector3D& mapPoint,
        aiVector3D& snappedPoint,
        float radiusLocal = 0.08425f,
        float tolerance = 0.006f
    ) const;

    aiVector3D projectOntoLongEdge(
        const aiVector3D& mapPoint,
        float edgeLocalZ
    ) const;

    void placeLocalPointAt(
        const aiVector3D& mapPoint,
        float localX,
        float localZ
    );

    bool isDragging() const;

    // Positive radians rotate anticlockwise.
    void rotate(float radians);

    void rotateQuarterTurn(int direction);

    // Restore the original angle.
    void resetOrientation();

    void setRotationPivot(float localX, float localZ);

    void draw(const Shader& shader) const;

private:
    Model& model;
    PlottingSurface surface;
    ToolFootprint footprint;

    float scale = 1.0f;

    float east = 0.0f;
    float north = 0.0f;
    float angle = 0.0f;

    float rotationPivotX = 0.0f;
    float rotationPivotZ = 0.0f;

    void setAngleAroundPivot(float newAngle);

    bool dragging = false;

    float grabEast = 0.0f;
    float grabNorth = 0.0f;

    float dot(
        const aiVector3D& a,
        const aiVector3D& b
    ) const;

    void constrainToMap();
    void updateTransform();
};
