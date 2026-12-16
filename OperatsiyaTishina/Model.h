#pragma once

#include <glad/glad.h>
#include <assimp/scene.h>
#include <assimp/matrix4x4.h>

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>



class Shader;

struct PickResult {
    std::string name;
    aiVector3D position;
    float distance = 0.0f;
};

struct PickingStatistics {
    double elapsedMs = 0.0;

    size_t meshesTested = 0;
    size_t meshesRejected = 0;

    size_t trianglesTested = 0;
    size_t trianglesAvailable = 0;
};

class Model {
public:


    static constexpr const char* deskLampBulbName = "Lamp \xE2\x80\xA2 opal bulb";

    static constexpr const char* mapLampBulbName = "Lamp2 \xE2\x80\xA2 Bulb";

    static constexpr const char* mapLampBulbMaterialName = "Lamp \xE2\x80\xA2 tungsten bulb.001";

    explicit Model(const std::string& path);
    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    void draw(
        const Shader& shader,
        const Shader* crtShader = nullptr,
        const Shader* playbackShader = nullptr,
        const Shader* bearingsShader = nullptr
    ) const;


    static void setPickingDiagnostics(bool enabled) {
        pickingDiagnosticsEnabled = enabled;
        lastPickingStatistics = {};
    }

    static const PickingStatistics& getPickingStatistics() {
        return lastPickingStatistics;
    }



    // Set visual rotation of radio tuning knob.
    void setTuningRotation(float degrees);

    // Set visual rotation of radio gain knob.
    void setGainRotation(float degrees);

    // Set visual rotation of radio fine-tuning knob.
    void setFineTuneRotation(float degrees);

    void setBandwidthRotation(float degrees);

    void setTransform(const aiMatrix4x4& transform);

    void setMeshGroupTransform(
        const std::string& prefix,
        const aiMatrix4x4& transform
    );

    // Return nearest object intersected by a ray.
    std::optional<PickResult> pick(
        const aiVector3D& origin,
        const aiVector3D& direction
    ) const;

    // Find centre of a named object or group of similarly named meshes.
    std::optional<aiVector3D> objectCentre(
        const std::string& name,
        bool includeNumberedVariants = false,
        const std::string& materialName = ""
    ) const;

    aiVector3D centre() const;
    float radius() const;
    size_t meshCount() const;

private:
    struct Mesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLuint textureID = 0;

        GLsizei indexCount = 0;
        std::string name;
        std::string materialName;

        float colour[3] = { 0.67f, 0.72f, 0.69f };

        // CPU-side geometry used for mouse picking.
        std::vector<aiVector3D> positions;
        std::vector<unsigned int> indices;


        aiVector3D pickingBoundsMin{};
        aiVector3D pickingBoundsMax{};

    };

    std::vector<Mesh> meshes;

    aiMatrix4x4 modelTransform;

    std::unordered_map<std::string, aiMatrix4x4> meshGroupTransforms;

    // Tuning knob animation state.
    float tuningAngleRadians = 0.0f;

    aiVector3D tuningPivot = aiVector3D(0.0f, 0.0f, 0.0f);

    bool tuningPivotReady = false;


    // Gain knob animation state.
    float gainAngleRadians = 0.0f;

    aiVector3D gainPivot = aiVector3D(0.0f, 0.0f, 0.0f);

    bool gainPivotReady = false;


    // Fine-tuning knob animation state.
    float fineTuneAngleRadians = 0.0f;

    aiVector3D fineTunePivot = aiVector3D(0.0f, 0.0f, 0.0f);

    bool fineTunePivotReady = false;


    // Bandwidth knob animation state.
    aiVector3D bandwidthPivot{};

    bool bandwidthPivotReady = false;

    float bandwidthAngleRadians = 0.0f;



    inline static bool pickingDiagnosticsEnabled = false;

    inline static PickingStatistics lastPickingStatistics{};


    // Store each loaded image once.
    std::unordered_map<std::string, GLuint> textureCache;


    aiVector3D boundsMin;
    aiVector3D boundsMax;

    void processNode(
        const aiNode* node,
        const aiScene* scene,
        const aiMatrix4x4& parentTransform
    );

    void uploadMesh(
        const aiMesh* mesh,
        const aiScene* scene,
        const aiMatrix4x4& worldTransform,
        const std::string& objectName
    );

    void release();
};
