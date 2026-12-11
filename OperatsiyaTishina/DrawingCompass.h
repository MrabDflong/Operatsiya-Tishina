#pragma once

#include "Model.h"
#include "PlottingTool.h"

class DrawingCompass {
public:
    DrawingCompass(
        Model& model,
        const PlottingSurface& surface,
        float scale,
        float startingEast,
        float startingNorth
    );

    void setNeedlePosition(float east, float north);

    void setOpeningDegrees(float degrees);

    void setRotationRadians(float radians);

    void rotateQuarterTurn(int direction);

    float getOpeningDegrees() const;
    float getRotationRadians() const;
    float getRadius() const;

    aiVector3D getNeedlePosition() const;
    aiVector3D getPencilPosition() const;

    void draw(const Shader& shader) const;

private:
    Model& model;
    PlottingSurface surface;

    float scale = 1.0f;

    float needleEast = 0.0f;
    float needleNorth = 0.0f;

    float openingDegrees = 32.0f;
    float rotationRadians = 0.0f;

    float radius = 0.0f;

    aiMatrix4x4 hingeRotation(float radians) const;

    void updateTransform();
};