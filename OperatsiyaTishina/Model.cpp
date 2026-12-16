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
#include <chrono>


namespace {
	bool isRotatingTuningMesh(const std::string& name) {

		// Main body of tuning knob, but not its fixed collar.
		bool isTuneBody =
			name.rfind("Tune ", 0) == 0 &&
			name.find("collar") == std::string::npos;

		// Decorative parts identified in earlier picking logs.
		bool isTuneGrip =
			name.rfind("Grip ", 0) == 0 &&
			name.find(".006") != std::string::npos;

		return isTuneBody || isTuneGrip;
	}

	bool isRotatingGainMesh(const std::string& name) {

		// Gain knob components, excluding its fixed collar.
		bool isGainBody =
			name.rfind("Beat_Frequency", 0) == 0 &&
			name.find("collar") == std::string::npos;

		// Grip and decorative index belonging to right knob.
		bool isGainGrip =
			name.rfind("Grip ", 0) == 0 &&
			name.find(".005") != std::string::npos;

		return isGainBody || isGainGrip;
	}

	bool isRotatingFineTuneMesh(const std::string& name) {
		// Fine-tuning knob body, excluding its fixed collar.
		bool isFineBody =
			name.rfind("Fine_Tune", 0) == 0 &&
			name.find("collar") == std::string::npos;

		// Grip and decorative index belonging to left knob.
		bool isFineGrip =
			name.rfind("Grip ", 0) == 0 &&
			name.find(".004") != std::string::npos;

		return isFineBody || isFineGrip;
	}

	bool isRotatingBandwidthMesh(const std::string& name) {
		return
			(name.rfind("Grip ", 0) == 0 &&
				(name.find("index.011") != std::string::npos ||
					name.find("inset cap.011") != std::string::npos)) ||
			(name.rfind("Receiver monitor ", 0) == 0 &&
				name.find("Contrast") != std::string::npos &&
				name.find("bakelite grip") != std::string::npos);
	}
}


namespace {
	float dotProduct(const aiVector3D& a, const aiVector3D& b) {
		return a.x * b.x + a.y * b.y + a.z * b.z;
	}

	// Check whether a ray intersects an axis-aligned bounding box.
	bool rayIntersectsAABB(
		const aiVector3D& origin,
		const aiVector3D& direction,
		const aiVector3D& boundsMin,
		const aiVector3D& boundsMax
	) {
		constexpr float padding = 0.00001f;

		float nearDistance = 0.0f;

		float farDistance =
			std::numeric_limits<float>::max();

		auto testAxis = [&](
			float rayOrigin,
			float rayDirection,
			float minimum,
			float maximum
			) {
				minimum -= padding;
				maximum += padding;

				// Handle rays parallel to this axis.
				if (rayDirection == 0.0f) {
					return rayOrigin >= minimum &&
						rayOrigin <= maximum;
				}

				float t1 =
					(minimum - rayOrigin) / rayDirection;

				float t2 =
					(maximum - rayOrigin) / rayDirection;

				if (t1 > t2) {
					std::swap(t1, t2);
				}

				nearDistance = std::max(nearDistance, t1);
				farDistance = std::min(farDistance, t2);

				return nearDistance <= farDistance;
			};

		return
			testAxis(origin.x, direction.x, boundsMin.x, boundsMax.x) &&
			testAxis(origin.y, direction.y, boundsMin.y, boundsMax.y) &&
			testAxis(origin.z, direction.z, boundsMin.z, boundsMax.z);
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

		if (objectName != "City beyond glass") {
			boundsMin.x = std::min(boundsMin.x, position.x);
			boundsMin.y = std::min(boundsMin.y, position.y);
			boundsMin.z = std::min(boundsMin.z, position.z);

			boundsMax.x = std::max(boundsMax.x, position.x);
			boundsMax.y = std::max(boundsMax.y, position.y);
			boundsMax.z = std::max(boundsMax.z, position.z);
		}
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

		aiString materialName;

		if (material->Get(AI_MATKEY_NAME, materialName) == AI_SUCCESS) {
			gpuMesh.materialName = materialName.C_Str();
		}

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

	// Calculate the mesh's picking boundaries once.
	if (!gpuMesh.positions.empty()) {

		gpuMesh.pickingBoundsMin = gpuMesh.positions.front();
		gpuMesh.pickingBoundsMax = gpuMesh.positions.front();

		for (const aiVector3D& position : gpuMesh.positions) {

			gpuMesh.pickingBoundsMin.x = std::min(gpuMesh.pickingBoundsMin.x, position.x);

			gpuMesh.pickingBoundsMin.y = std::min(gpuMesh.pickingBoundsMin.y, position.y);

			gpuMesh.pickingBoundsMin.z = std::min(gpuMesh.pickingBoundsMin.z, position.z);

			gpuMesh.pickingBoundsMax.x = std::max(gpuMesh.pickingBoundsMax.x, position.x);

			gpuMesh.pickingBoundsMax.y = std::max(gpuMesh.pickingBoundsMax.y, position.y);

			gpuMesh.pickingBoundsMax.z = std::max(gpuMesh.pickingBoundsMax.z, position.z);
		}
	}

	meshes.push_back(std::move(gpuMesh));
}


void Model::setTransform(const aiMatrix4x4& transform) {
	modelTransform = transform;
}

void Model::setMeshGroupTransform(const std::string& prefix, const aiMatrix4x4& transform) {
	meshGroupTransforms[prefix] = transform;
}


void Model::draw(const Shader& shader, const Shader* crtShader, const Shader* playbackShader, const Shader* bearingsShader) const {
	glActiveTexture(GL_TEXTURE0);

	auto drawMeshes = [&](bool transparentPass) {

		for (const Mesh& mesh : meshes) {

			const bool isWindowGlass = mesh.materialName == "Window \xE2\x80\xA2 dusty edges and rain";

			const bool isExterior = mesh.name == "City beyond glass";

			if (isWindowGlass != transparentPass) {
				continue;
			}

			bool isSignalScreen = mesh.name == "Monitor_Signal";

			bool isPlaybackScreen = mesh.name == "Monitor_Playback";

			// Lower-right bearings CRT.
			bool isBearingsScreen = mesh.name == "Monitor_Bearings";

			// Use the ordinary room shader by default.
			const Shader* selectedShader = &shader;

			if (isSignalScreen && crtShader != nullptr) {
				selectedShader = crtShader;
			}
			else if (isPlaybackScreen && playbackShader != nullptr) {
				selectedShader = playbackShader;
			}
			else if (isBearingsScreen && bearingsShader != nullptr) {
				selectedShader = bearingsShader;
			}

			const Shader& activeShader = *selectedShader;

			activeShader.use();

			// Identify the CRT's red status lamp and exclude numbered variants such as .001 and .002.
			bool isPilotLight =
				mesh.name.rfind("CRT", 0) == 0 &&
				mesh.name.find("red pilot") != std::string::npos &&
				mesh.name.find("red pilot.") == std::string::npos;

			// Only Recording CRT pilot light.
			bool isPlaybackPilot =
				mesh.name.rfind("CRT", 0) == 0 &&
				mesh.name.find("red pilot.002") != std::string::npos;

			// Bearings CRT pilot.
			bool isBearingsPilot =
				mesh.name.rfind("CRT", 0) == 0 &&
				mesh.name.find("red pilot.001") != std::string::npos;


			// Set the pilot-light flag for the ordinary scene shader.
			if (!isSignalScreen && !isPlaybackScreen && !isBearingsScreen) {

				// Frequency light.
				activeShader.setInt("uPilotLight", isPilotLight ? 1 : 0);

				// Recording light.
				activeShader.setInt("uPlaybackPilot", isPlaybackPilot ? 1 : 0);

				// Bearings light.
				activeShader.setInt("uBearingsPilot", isBearingsPilot ? 1 : 0);

				const bool isLampBulb = mesh.name == Model::deskLampBulbName || (mesh.name == Model::mapLampBulbName && mesh.materialName == Model::mapLampBulbMaterialName);

				activeShader.setInt("uLampBulb", isLampBulb ? 1 : 0);

				activeShader.setInt("uWindowGlass", isWindowGlass ? 1 : 0);

				activeShader.setInt("uExterior", isExterior ? 1 : 0);
			}

			activeShader.setInt("uBaseTexture", 0);


			// Start with an identity matrix (no transformation).
			aiMatrix4x4 meshTransform;

			if (tuningPivotReady && isRotatingTuningMesh(mesh.name)) {
				float c = std::cos(tuningAngleRadians);
				float s = std::sin(tuningAngleRadians);

				// Rotate around Z axis.
				meshTransform.a1 = c;
				meshTransform.a2 = -s;

				meshTransform.b1 = s;
				meshTransform.b2 = c;

				// Translate so rotation occurs around knob's centre.
				meshTransform.a4 = tuningPivot.x - c * tuningPivot.x + s * tuningPivot.y;

				meshTransform.b4 = tuningPivot.y - s * tuningPivot.x - c * tuningPivot.y;
			}


			// Apply the gain knob rotation independently.
			if (gainPivotReady && isRotatingGainMesh(mesh.name)) {
				float c = std::cos(gainAngleRadians);
				float s = std::sin(gainAngleRadians);

				// Rotate around Z axis.
				meshTransform.a1 = c;
				meshTransform.a2 = -s;

				meshTransform.b1 = s;
				meshTransform.b2 = c;

				// Rotate around the gain knob's own centre.
				meshTransform.a4 = gainPivot.x - c * gainPivot.x + s * gainPivot.y;

				meshTransform.b4 = gainPivot.y - s * gainPivot.x - c * gainPivot.y;
			}

			// Apply fine-tuning knob rotation.
			if (fineTunePivotReady && isRotatingFineTuneMesh(mesh.name)) {
				float c = std::cos(fineTuneAngleRadians);
				float s = std::sin(fineTuneAngleRadians);

				meshTransform.a1 = c;
				meshTransform.a2 = -s;

				meshTransform.b1 = s;
				meshTransform.b2 = c;

				meshTransform.a4 = fineTunePivot.x - c * fineTunePivot.x + s * fineTunePivot.y;

				meshTransform.b4 = fineTunePivot.y - s * fineTunePivot.x - c * fineTunePivot.y;
			}


			if (bandwidthPivotReady && isRotatingBandwidthMesh(mesh.name)) {
				float c = std::cos(bandwidthAngleRadians);
				float s = std::sin(bandwidthAngleRadians);

				meshTransform.a1 = c;
				meshTransform.a2 = -s;

				meshTransform.b1 = s;
				meshTransform.b2 = c;

				meshTransform.a4 = bandwidthPivot.x - c * bandwidthPivot.x + s * bandwidthPivot.y;

				meshTransform.b4 = bandwidthPivot.y - s * bandwidthPivot.x - c * bandwidthPivot.y;
			}


			for (const auto& group : meshGroupTransforms) {
				if (mesh.name.rfind(group.first, 0) == 0) {
					meshTransform = group.second * meshTransform;
					break;
				}
			}


			// Send this mesh's transformation to vertex shader.
			aiMatrix4x4 finalTransform = modelTransform * meshTransform;


			activeShader.setMat4(
				"uMeshTransform",
				&finalTransform.a1
			);



			activeShader.setVec3(
				"uBaseColour",
				mesh.colour[0],
				mesh.colour[1],
				mesh.colour[2]
			);

			activeShader.setInt(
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
	};

	// Render all opaque geometry.
	drawMeshes(false);

	const bool hasWindowGlass = std::any_of(meshes.begin(), meshes.end(),
		[](const Mesh& mesh) {
			return mesh.materialName == "Window \xE2\x80\xA2 dusty edges and rain";
		}
	);

	if (hasWindowGlass) {

		glEnable(GL_BLEND);

		glBlendFunc(
			GL_SRC_ALPHA,
			GL_ONE_MINUS_SRC_ALPHA
		);

		glDepthMask(GL_FALSE);

		drawMeshes(true);

		glDepthMask(GL_TRUE);

		glDisable(GL_BLEND);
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



	std::optional<PickResult> Model::pick(const aiVector3D & origin, const aiVector3D & direction) const {

		const auto pickingStart = std::chrono::steady_clock::now();

		PickingStatistics statistics{};


		float closestDistance = std::numeric_limits<float>::max();
		std::optional<PickResult> selectedObject;

		// Transform mouse ray back into imported model's coordinate system.
		aiMatrix4x4 inverseTransform = modelTransform;
		inverseTransform.Inverse();

		aiVector3D baseModelOrigin = inverseTransform * origin;

		aiVector3D baseModelDirection = inverseTransform * (origin + direction) - baseModelOrigin;

		for (const Mesh& mesh : meshes) {
			aiVector3D modelOrigin = baseModelOrigin;
			aiVector3D modelDirection = baseModelDirection;

			for (const auto& group : meshGroupTransforms) {
				if (mesh.name.rfind(group.first, 0) == 0) {
					aiMatrix4x4 inverseGroup = group.second;

					inverseGroup.Inverse();

					aiVector3D transformedOrigin =
						inverseGroup * modelOrigin;

					modelDirection =
						inverseGroup * (modelOrigin + modelDirection) -
						transformedOrigin;

					modelOrigin = transformedOrigin;

					break;
				}
			}

			aiVector3D localOrigin = modelOrigin;
			aiVector3D localDirection = modelDirection;

			if (tuningPivotReady && isRotatingTuningMesh(mesh.name)) {

				// Transform picking ray by inverse knob rotation.
				float c = std::cos(tuningAngleRadians);
				float s = std::sin(tuningAngleRadians);

				float x = modelOrigin.x - tuningPivot.x;
				float y = modelOrigin.y - tuningPivot.y;

				localOrigin.x = tuningPivot.x + c * x + s * y;
				localOrigin.y = tuningPivot.y - s * x + c * y;

				localDirection.x = c * modelDirection.x + s * modelDirection.y;
				localDirection.y = -s * modelDirection.x + c * modelDirection.y;
			}


			// Transform picking ray into gain knob's original coordinate system.
			if (gainPivotReady && isRotatingGainMesh(mesh.name)) {
				float c = std::cos(gainAngleRadians);
				float s = std::sin(gainAngleRadians);

				float x = modelOrigin.x - gainPivot.x;
				float y = modelOrigin.y - gainPivot.y;

				localOrigin.x = gainPivot.x + c * x + s * y;
				localOrigin.y = gainPivot.y - s * x + c * y;

				localDirection.x = c * modelDirection.x + s * modelDirection.y;
				localDirection.y = -s * modelDirection.x + c * modelDirection.y;
			}

			// Transform picking ray into fine-tuning knob's original coordinate system.
			if (fineTunePivotReady && isRotatingFineTuneMesh(mesh.name)) {
				float c = std::cos(fineTuneAngleRadians);
				float s = std::sin(fineTuneAngleRadians);

				float x = modelOrigin.x - fineTunePivot.x;
				float y = modelOrigin.y - fineTunePivot.y;

				localOrigin.x = fineTunePivot.x + c * x + s * y;
				localOrigin.y = fineTunePivot.y - s * x + c * y;

				localDirection.x = c * modelDirection.x + s * modelDirection.y;
				localDirection.y = -s * modelDirection.x + c * modelDirection.y;
			}


			if (bandwidthPivotReady && isRotatingBandwidthMesh(mesh.name)) {
				float c = std::cos(bandwidthAngleRadians);
				float s = std::sin(bandwidthAngleRadians);

				float x = modelOrigin.x - bandwidthPivot.x;
				float y = modelOrigin.y - bandwidthPivot.y;

				localOrigin.x = bandwidthPivot.x + c * x + s * y;
				localOrigin.y = bandwidthPivot.y - s * x + c * y;

				localDirection.x = c * modelDirection.x + s * modelDirection.y;
				localDirection.y = -s * modelDirection.x + c * modelDirection.y;
			}


			// Reject meshes that cannot intersect the picking ray.
			if (pickingDiagnosticsEnabled) {
				++statistics.meshesTested;

				statistics.trianglesAvailable +=
					mesh.indices.size() / 3;
			}

			// Reject meshes that cannot intersect the picking ray.
			if (mesh.positions.empty() || !rayIntersectsAABB(localOrigin, localDirection, mesh.pickingBoundsMin, mesh.pickingBoundsMax)) {

				if (pickingDiagnosticsEnabled) {
					++statistics.meshesRejected;
				}

				continue;
			}

			if (pickingDiagnosticsEnabled) {
				statistics.trianglesTested += mesh.indices.size() / 3;
			}

			for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {

				const aiVector3D& a = mesh.positions[mesh.indices[i]];
				const aiVector3D& b = mesh.positions[mesh.indices[i + 1]];
				const aiVector3D& c = mesh.positions[mesh.indices[i + 2]];

				float distance = 0.0f;

				if (rayIntersectsTriangle(localOrigin, localDirection, a, b, c, distance)) {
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

		if (pickingDiagnosticsEnabled) {

			const auto pickingEnd = std::chrono::steady_clock::now();

			statistics.elapsedMs = std::chrono::duration<double, std::milli>(pickingEnd - pickingStart).count();

			lastPickingStatistics = statistics;
		}

		return selectedObject;
	}


	std::optional<aiVector3D> Model::objectCentre(const std::string & name, bool includeNumberedVariants, const std::string & materialName) const {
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

			if (!materialName.empty() && mesh.materialName != materialName) {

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



	void Model::setTuningRotation(float degrees) {
		// Find knob's centre first time this method's called.
		if (!tuningPivotReady) {
			constexpr float limit = std::numeric_limits<float>::max();

			aiVector3D minimum(limit, limit, limit);
			aiVector3D maximum(-limit, -limit, -limit);

			bool found = false;

			for (const Mesh& mesh : meshes) {
				if (!isRotatingTuningMesh(mesh.name)) {
					continue;
				}

				for (const aiVector3D& position : mesh.positions) {
					minimum.x = std::min(minimum.x, position.x);
					minimum.y = std::min(minimum.y, position.y);
					minimum.z = std::min(minimum.z, position.z);

					maximum.x = std::max(maximum.x, position.x);
					maximum.y = std::max(maximum.y, position.y);
					maximum.z = std::max(maximum.z, position.z);

					found = true;
				}
			}

			if (found) {
				tuningPivot = (minimum + maximum) * 0.5f;
			}
			else {
				std::cerr << "Warning: Tuning knob meshes not found.\n";
			}

			tuningPivotReady = true;
		}

		// Convert degrees to radians for trigonometric functions.
		constexpr float pi = 3.14159265358979323846f;

		tuningAngleRadians = degrees * pi / 180.0f;
	}


	void Model::setGainRotation(float degrees) {

		// Find the gain knob's centre on the first call.
		if (!gainPivotReady) {
			constexpr float limit = std::numeric_limits<float>::max();

			aiVector3D minimum(limit, limit, limit);
			aiVector3D maximum(-limit, -limit, -limit);

			bool found = false;

			for (const Mesh& mesh : meshes) {
				if (!isRotatingGainMesh(mesh.name)) {
					continue;
				}

				for (const aiVector3D& position : mesh.positions) {
					minimum.x = std::min(minimum.x, position.x);
					minimum.y = std::min(minimum.y, position.y);
					minimum.z = std::min(minimum.z, position.z);

					maximum.x = std::max(maximum.x, position.x);
					maximum.y = std::max(maximum.y, position.y);
					maximum.z = std::max(maximum.z, position.z);

					found = true;
				}
			}

			if (found) {
				gainPivot = (minimum + maximum) * 0.5f;
			}
			else {
				std::cerr << "Warning: Gain knob meshes not found.\n";
			}

			gainPivotReady = true;
		}

		constexpr float pi = 3.14159265358979323846f;

		gainAngleRadians = degrees * pi / 180.0f;
	}


	void Model::setFineTuneRotation(float degrees) {
		if (!fineTunePivotReady) {
			constexpr float limit = std::numeric_limits<float>::max();

			aiVector3D minimum(limit, limit, limit);
			aiVector3D maximum(-limit, -limit, -limit);

			bool found = false;

			for (const Mesh& mesh : meshes) {
				if (!isRotatingFineTuneMesh(mesh.name)) {
					continue;
				}

				for (const aiVector3D& position : mesh.positions) {
					minimum.x = std::min(minimum.x, position.x);
					minimum.y = std::min(minimum.y, position.y);
					minimum.z = std::min(minimum.z, position.z);

					maximum.x = std::max(maximum.x, position.x);
					maximum.y = std::max(maximum.y, position.y);
					maximum.z = std::max(maximum.z, position.z);

					found = true;
				}
			}

			if (found) {
				fineTunePivot = (minimum + maximum) * 0.5f;
			}
			else {
				std::cerr << "Warning: Fine-tuning knob meshes not found.\n";
			}

			fineTunePivotReady = true;
		}

		constexpr float pi = 3.14159265358979323846f;

		fineTuneAngleRadians = degrees * pi / 180.0f;
	}



	void Model::setBandwidthRotation(float degrees) {
		if (!bandwidthPivotReady) {
			const float limit = std::numeric_limits<float>::max();

			aiVector3D minimum(limit, limit, limit);
			aiVector3D maximum(-limit, -limit, -limit);

			bool found = false;

			for (const Mesh& mesh : meshes) {
				bool isCap =
					mesh.name.rfind("Grip ", 0) == 0 &&
					mesh.name.find("inset cap.011") != std::string::npos;

				if (!isCap) {
					continue;
				}

				for (const aiVector3D& position : mesh.positions) {
					minimum.x = std::min(minimum.x, position.x);
					minimum.y = std::min(minimum.y, position.y);
					minimum.z = std::min(minimum.z, position.z);

					maximum.x = std::max(maximum.x, position.x);
					maximum.y = std::max(maximum.y, position.y);
					maximum.z = std::max(maximum.z, position.z);

					found = true;
				}
			}

			if (found) {
				bandwidthPivot = (minimum + maximum) * 0.5f;
				bandwidthPivotReady = true;
			}
			else {
				std::cerr << "Warning: Bandwidth knob cap not found.\n";
				return;
			}
		}

		constexpr float pi = 3.14159265358979323846f;

		bandwidthAngleRadians = degrees * pi / 180.0f;
	}


