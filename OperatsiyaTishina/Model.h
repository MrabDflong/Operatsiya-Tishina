#pragma once

#include <glad/glad.h>
#include <assimp/scene.h>

#include <string>
#include <unordered_map>
#include <vector>



class Shader;

class Model {
public:
    explicit Model(const std::string& path);
    ~Model();

    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    void draw(const Shader& shader) const;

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
