#include "Model.h"
#include "Shader.h"
#include "Texture.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/material.h>
#include <assimp/matrix3x3.h>

#include <algorithm>
#include <assimp/vector3.inl>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>


namespace {
    float dotProduct(const aiVector3D& a, const aiVector3D& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    bool rayIntersectsTriangle(
        const aiVector3D& origin,
        const aiVector3D& direction,
        const aiVector3D& a,
        const aiVector3D& b,
        const aiVector3D& c,
        float& distance
    ) {
        constexpr float epsilon = 0.000001f;

        aiVector3D edge1 = b - a;
        aiVector3D edge2 = c - a;

        aiVector3D p = direction ^ edge2;
        float determinant = dotProduct(edge1, p);

        if (std::abs(determinant) < epsilon) {
            return false;
        }

        float inverseDeterminant = 1.0f / determinant;

        aiVector3D t = origin - a;
        float u = dotProduct(t, p) * inverseDeterminant;

        if (u < 0.0f || u > 1.0f) {
            return false;
        }

        aiVector3D q = t ^ edge1;
        float v = dotProduct(direction, q) * inverseDeterminant;

        if (v < 0.0f || u + v > 1.0f) {
            return false;
        }

        distance = dotProduct(edge2, q) * inverseDeterminant;

        return distance > epsilon;
    }
}



Model::Model(const std::string& path) {
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices |
        aiProcess_FlipUVs
    );

    if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        throw std::runtime_error("Failed to load model: " + std::string(importer.GetErrorString()));
    }

    std::cout << "Imported meshes: " << scene->mNumMeshes << '\n';
    std::cout << "Imported materials: " << scene->mNumMaterials << '\n';
    std::cout << "Embedded textures: " << scene->mNumTextures << '\n';

    constexpr float maximum = std::numeric_limits<float>::max();

    boundsMin = aiVector3D(maximum, maximum, maximum);
    boundsMax = aiVector3D(-maximum, -maximum, -maximum);

    try {
        // Start at root with an identity transformation.
        processNode(scene->mRootNode, scene, aiMatrix4x4());
    }
    catch (...) {
        release();
        throw;
    }

    if (meshes.empty()) {
        throw std::runtime_error("The model contains no drawable meshes.");
    }
}

Model::~Model() {
    release();
}

void Model::release() {
    for (const Mesh& mesh : meshes) {
        glDeleteBuffers(1, &mesh.ebo);
        glDeleteBuffers(1, &mesh.vbo);
        glDeleteVertexArrays(1, &mesh.vao);
    }

    meshes.clear();

    // Release each cached OpenGL texture exactly once.
    for (const auto& entry : textureCache) {
        GLuint textureID = entry.second;
        glDeleteTextures(1, &textureID);
    }

    textureCache.clear();
}

void Model::processNode(const aiNode* node, const aiScene* scene, const aiMatrix4x4& parentTransform) {

    // Combine parent's transformation with this node's.
    aiMatrix4x4 worldTransform = parentTransform * node->mTransformation;

    for (unsigned int i = 0; i < node->mNumMeshes; ++i) {
        const aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];

        uploadMesh(
            mesh,
            scene,
            worldTransform,
            node->mName.C_Str()
        );
    }

    // Recursively process child objects.
    for (unsigned int i = 0; i < node->mNumChildren; ++i) {
        processNode(node->mChildren[i], scene, worldTransform);
    }
}

void Model::uploadMesh(
    const aiMesh* mesh,
    const aiScene* scene,
    const aiMatrix4x4& worldTransform,
    const std::string& objectName
) {

    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    std::vector<aiVector3D> worldPositions;

    // Position (3), normal (3), UV coordinates (2).
    vertices.reserve(static_cast<size_t>(mesh->mNumVertices) * 8);
    worldPositions.reserve(mesh->mNumVertices);

    // Inverse-transpose handles normals under non-uniform scaling.
    aiMatrix3x3 normalMatrix(worldTransform);
    normalMatrix.Inverse().Transpose();

    for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
        aiVector3D position = worldTransform * mesh->mVertices[i];
        worldPositions.push_back(position);

        aiVector3D normal(0.0f, 1.0f, 0.0f);

        if (mesh->HasNormals()) {
            normal = normalMatrix * mesh->mNormals[i];
            normal.Normalize();
        }

        // Position: X, Y, Z.
        vertices.push_back(position.x);
        vertices.push_back(position.y);
        vertices.push_back(position.z);

        // Normal: X, Y, Z.
        vertices.push_back(normal.x);
        vertices.push_back(normal.y);
        vertices.push_back(normal.z);

        // Texture coordinates: U, V.
        if (mesh->HasTextureCoords(0)) {
            const aiVector3D& uv = mesh->mTextureCoords[0][i];

            vertices.push_back(uv.x);
            vertices.push_back(uv.y);
        }
        else {
            vertices.push_back(0.0f);
            vertices.push_back(0.0f);
        }

        boundsMin.x = std::min(boundsMin.x, position.x);
        boundsMin.y = std::min(boundsMin.y, position.y);
        boundsMin.z = std::min(boundsMin.z, position.z);

        boundsMax.x = std::max(boundsMax.x, position.x);
        boundsMax.y = std::max(boundsMax.y, position.y);
        boundsMax.z = std::max(boundsMax.z, position.z);
    }

    for (unsigned int i = 0; i < mesh->mNumFaces; ++i) {
        const aiFace& face = mesh->mFaces[i];

        for (unsigned int j = 0; j < face.mNumIndices; ++j) {
            indices.push_back(face.mIndices[j]);
        }
    }

    if (vertices.empty() || indices.empty()) {
        return;
    }


    Mesh gpuMesh;
    gpuMesh.name = objectName;
    gpuMesh.indexCount = static_cast<GLsizei>(indices.size());

    if (mesh->mMaterialIndex < scene->mNumMaterials) {
        const aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];

        // Read the material's base colour.
        aiColor4D colour(0.67f, 0.72f, 0.69f, 1.0f);

        if (material->Get(AI_MATKEY_BASE_COLOR, colour) != AI_SUCCESS) {
            material->Get(AI_MATKEY_COLOR_DIFFUSE, colour);
        }

        gpuMesh.colour[0] = colour.r;
        gpuMesh.colour[1] = colour.g;
        gpuMesh.colour[2] = colour.b;

        // Look for a base-colour image texture.
        if (mesh->HasTextureCoords(0)) {
            aiString texturePath;

            bool hasTexture =
                material->GetTexture(
                    aiTextureType_BASE_COLOR,
                    0,
                    &texturePath
                ) == AI_SUCCESS;

            // Some importers expose the same image as diffuse.
            if (!hasTexture) {
                hasTexture = material->GetTexture(
                    aiTextureType_DIFFUSE,
                    0,
                    &texturePath
                ) == AI_SUCCESS;
            }

            if (hasTexture) {
                std::string path = texturePath.C_Str();

                auto existing = textureCache.find(path);

                if (existing != textureCache.end()) {

                    // Reuse an image we've already uploaded.
                    gpuMesh.textureID = existing->second;
                }
                else {
                    const aiTexture* embedded = scene->GetEmbeddedTexture(path.c_str());

                    if (embedded != nullptr) {
                        GLuint textureID = loadEmbeddedTexture(*embedded);

                        textureCache.emplace(path, textureID);
                        gpuMesh.textureID = textureID;
                    }
                    else {
                        std::cerr << "Embedded texture not found: " << path << '\n';
                    }
                }
            }
        }
    }

    glGenVertexArrays(1, &gpuMesh.vao);
    glGenBuffers(1, &gpuMesh.vbo);
    glGenBuffers(1, &gpuMesh.ebo);

    glBindVertexArray(gpuMesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.vbo);
    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(),
        GL_STATIC_DRAW
    );

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpuMesh.ebo);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        indices.size() * sizeof(unsigned int),
        indices.data(),
        GL_STATIC_DRAW
    );

    // Vertex positions: first three floats.
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        8 * sizeof(float), nullptr
    );
    glEnableVertexAttribArray(0);

    // Vertex normals: next three floats.
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        8 * sizeof(float),
        reinterpret_cast<void*>(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);

    // UV coordinates: final two floats.
    glVertexAttribPointer(
        2, 2, GL_FLOAT, GL_FALSE,
        8 * sizeof(float),
        reinterpret_cast<void*>(6 * sizeof(float))
    );
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);

    // Retain geometry for mouse picking.
    gpuMesh.positions = std::move(worldPositions);
    gpuMesh.indices = std::move(indices);

    meshes.push_back(gpuMesh);
}

void Model::draw(const Shader& shader) const {
    glActiveTexture(GL_TEXTURE0);
    shader.setInt("uBaseTexture", 0);

    for (const Mesh& mesh : meshes) {
        shader.setVec3(
            "uBaseColour",
            mesh.colour[0],
            mesh.colour[1],
            mesh.colour[2]
        );

        shader.setInt(
            "uHasTexture",
            mesh.textureID != 0 ? 1 : 0
        );

        glBindTexture(GL_TEXTURE_2D, mesh.textureID);
        glBindVertexArray(mesh.vao);

        glDrawElements(
            GL_TRIANGLES,
            mesh.indexCount,
            GL_UNSIGNED_INT,
            nullptr
        );
    }

    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

aiVector3D Model::centre() const {
    return (boundsMin + boundsMax) * 0.5f;
}

float Model::radius() const {
    aiVector3D dimensions = boundsMax - boundsMin;

    float diagonal = std::sqrt(
        dimensions.x * dimensions.x +
        dimensions.y * dimensions.y +
        dimensions.z * dimensions.z
    );

    return std::max(diagonal * 0.5f, 0.5f);
}

size_t Model::meshCount() const {
    return meshes.size();
}



std::optional<PickResult> Model::pick(const aiVector3D& origin, const aiVector3D& direction) const {
    float closestDistance = std::numeric_limits<float>::max();
    std::optional<PickResult> selectedObject;

    for (const Mesh& mesh : meshes) {
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const aiVector3D& a = mesh.positions[mesh.indices[i]];
            const aiVector3D& b = mesh.positions[mesh.indices[i + 1]];
            const aiVector3D& c = mesh.positions[mesh.indices[i + 2]];

            float distance = 0.0f;

            if (rayIntersectsTriangle(
                origin, direction, a, b, c, distance
            )) {
                if (distance < closestDistance) {
                    closestDistance = distance;

                    selectedObject = PickResult{
                        mesh.name,
                        origin + direction * distance,
                        distance
                    };
                }
            }
        }
    }

    return selectedObject;
}


std::optional<aiVector3D> Model::objectCentre(const std::string& name, bool includeNumberedVariants) const {
    constexpr float maximum = std::numeric_limits<float>::max();

    aiVector3D minimum(maximum, maximum, maximum);
    aiVector3D maximumPoint(-maximum, -maximum, -maximum);

    bool found = false;

    for (const Mesh& mesh : meshes) {
        bool matches = mesh.name == name;

        // Include names.
        if (includeNumberedVariants) {
            matches = matches || mesh.name.rfind(name + ".", 0) == 0;
        }

        if (!matches) {
            continue;
        }

        for (const aiVector3D& position : mesh.positions) {
            minimum.x = std::min(minimum.x, position.x);
            minimum.y = std::min(minimum.y, position.y);
            minimum.z = std::min(minimum.z, position.z);

            maximumPoint.x = std::max(maximumPoint.x, position.x);
            maximumPoint.y = std::max(maximumPoint.y, position.y);
            maximumPoint.z = std::max(maximumPoint.z, position.z);

            found = true;
        }
    }

    if (!found) {
        return std::nullopt;
    }

    return (minimum + maximumPoint) * 0.5f;
}


