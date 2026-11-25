#pragma once

#include <glad/glad.h>
#include <assimp/scene.h>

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

class Model {
public:
    explicit Model(const std::string& path);
    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    void draw(const Shader& shader) const;

    // Return nearest object intersected by a ray.
    std::optional<PickResult> pick(
        const aiVector3D& origin,
        const aiVector3D& direction
    ) const;

    // Find centre of a named object or group of similarly named meshes.
    std::optional<aiVector3D> objectCentre(
        const std::string& name,
        bool includeNumberedVariants = false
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

        float colour[3] = { 0.67f, 0.72f, 0.69f };

        // CPU-side geometry used for mouse picking.
        std::vector<aiVector3D> positions;
        std::vector<unsigned int> indices;
    };

    std::vector<Mesh> meshes;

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
