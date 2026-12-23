#include "scene.h"

namespace
{
DirectX::XMMATRIX buildTransformMatrix(const component::transform &transform)
{
    using namespace DirectX;

    XMVECTOR translation = XMLoadFloat4(&transform.position);
    XMVECTOR rotation = XMLoadFloat4(&transform.rotation);
    XMVECTOR scale = XMLoadFloat4(&transform.scale);

    XMMATRIX rotationMatrix = XMMatrixRotationRollPitchYawFromVector(rotation);
    XMMATRIX scaleMatrix = XMMatrixScalingFromVector(scale);

    XMMATRIX result = XMMatrixMultiply(rotationMatrix, scaleMatrix);
    // CHANGES: Użyto przenośnego XMVectorSetW zamiast MSVC-owego pola unii .m128_f32[3] (ISS-10).
    result.r[3] = XMVectorSetW(translation, 1.0f);
    return result;
}
} // namespace

void scene::initScene()
{
    using namespace DirectX;

    // Camera object
    mainCamera.setPosition(glm::vec3(25.f, -5.0f, -60.0f));

    // Objects in the scene
    suzanne = registry.create();
    suzanne_smooth = registry.create();
    icoSphere = registry.create();
    testCube = registry.create();
    companionCube = registry.create();
    squareFloor = registry.create();
    simpleCube = registry.create();
    lightGizmo = registry.create();
    donut = registry.create();

    size_t i = 0;
    for (size_t y = 0; y < c_arraySize; y++)
        for (size_t x = 0; x < c_arraySize; x++)
            for (size_t z = 0; z < c_arraySize; z++)
            {
                cubes[i] = registry.create();
                registry.emplace<component::motion>(
                    cubes[i], XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                    XMFLOAT4A(XMConvertToRadians(-30.0f - i / 8000.f), XMConvertToRadians(-15.0f - i / 8000.f), 0.f, 0.f));
                auto &transform = registry.emplace<component::transform>(cubes[i++]);
                XMStoreFloat4A(&transform.position, {x * 2.5f, y * 2.5f, z * 2.5f, 0.0f});
                XMStoreFloat4A(&transform.rotation, XMVectorZero());
                XMStoreFloat4A(&transform.scale, {0.8f, 0.8f, 0.8f, 0.0f});
            }

    registry.emplace<component::name>(suzanne, "suzanne");
    registry.emplace<component::name>(suzanne_smooth, "suzanne_smooth");
    registry.emplace<component::name>(icoSphere, "icoSphere");
    registry.emplace<component::name>(testCube, "testCube");
    registry.emplace<component::name>(companionCube, "companionCube");
    registry.emplace<component::name>(squareFloor, "squareFloor");
    registry.emplace<component::name>(simpleCube, "simpleCube");
    registry.emplace<component::name>(lightGizmo, "lightGizmo");
    registry.emplace<component::name>(donut, "donut");

    registry.emplace<component::mesh>(suzanne);
    registry.emplace<component::mesh>(suzanne_smooth);
    registry.emplace<component::mesh>(icoSphere);
    registry.emplace<component::mesh>(testCube);
    registry.emplace<component::mesh>(companionCube);
    registry.emplace<component::mesh>(squareFloor);
    registry.emplace<component::mesh>(simpleCube);
    registry.emplace<component::mesh>(lightGizmo);
    registry.emplace<component::mesh>(donut);

    registry.emplace<component::motion>(suzanne, XMFLOAT4A(0.6f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(60.0f), 0.0f, 0.0f));
    registry.emplace<component::motion>(suzanne_smooth, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(-60.0f), 0.0f, 0.0f));
    registry.emplace<component::motion>(icoSphere, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(30.0f), 0.0f, 0.0f));
    registry.emplace<component::motion>(testCube, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(10.0f), XMConvertToRadians(-15.0f), 0.0f));
    registry.emplace<component::motion>(companionCube, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(-20.0f), 0.0f, 0.0f));
    registry.emplace<component::motion>(squareFloor, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(-20.0f), XMConvertToRadians(10.0f), 0.0f));
    registry.emplace<component::motion>(
        simpleCube, XMFLOAT4A(0.f, 0.f, 0.f, 0.f),
        XMFLOAT4A(XMConvertToRadians(30.f), XMConvertToRadians(20.f), XMConvertToRadians(10.f), 0.0f));
    registry.emplace<component::motion>(lightGizmo, XMFLOAT4A(0.f, 0.f, 0.f, 0.f), XMFLOAT4A(0.f, 0.f, 0.f, 0.f));
    
    registry.emplace<component::motion>(donut, XMFLOAT4A(0.0f, 0.f, 0.f, 0.f),
                                        XMFLOAT4A(0.0f, XMConvertToRadians(15.0f), XMConvertToRadians(10.0f), 0.0f));


    registry.emplace<component::transform>(suzanne, XMFLOAT4A(0, -5, 4, 0));
    registry.emplace<component::transform>(suzanne_smooth, XMFLOAT4A(5, -5, 4, 0.f), XMFLOAT4A(0, 0, 0, 0),
                                           XMFLOAT4A(2.f, 2.f, 2.f, 0.f));
    registry.emplace<component::transform>(icoSphere, XMFLOAT4A(10, -5, 4, 0.f));
    registry.emplace<component::transform>(testCube, XMFLOAT4A(15, -5, 4, 0.f));
    registry.emplace<component::transform>(companionCube, XMFLOAT4A(20, -5, 4, 0.f), XMFLOAT4A(0, 0, 0, 0),
                                           XMFLOAT4A(3.f, 3.f, 3.f, 0.f));
    registry.emplace<component::transform>(squareFloor, XMFLOAT4A(27.5, -5, 4, 0.f));
    registry.emplace<component::transform>(simpleCube, XMFLOAT4A(35, -5, 4, 0.f));
    registry.emplace<component::transform>(lightGizmo, XMFLOAT4A(ubo.lightPos.x, ubo.lightPos.y, ubo.lightPos.z, 0.f),
                                           XMFLOAT4A(0, 0, 0, 0), XMFLOAT4A(0.5f, 0.5f, 0.5f, 0.f));
    registry.emplace<component::transform>(donut, XMFLOAT4A(20, -10, 6, 0),XMFLOAT4A(0,0,0,0),XMFLOAT4A(10,10,10,0));

    loadModel(suzanne, "models/suzanne.fbx");
    loadModel(suzanne_smooth, "models/suzanne_smooth.fbx");
    loadModel(icoSphere, "models/icoSphere.fbx");
    loadModel(testCube, "models/testCube.fbx");
    loadModel(companionCube, "models/CompanionCube.fbx");
    loadModel(squareFloor, "models/squareFloor.fbx");
    loadModel(simpleCube, "models/simpleCube.fbx");
    loadModel(lightGizmo, "models/icoSphere.fbx");
    loadModel(donut, "models/kettles.fbx");

    for (int i = 0; i < cubes.size(); i++)
    {
        registry.emplace<component::mesh>(cubes[i]) = registry.get<component::mesh>(simpleCube);
        registry.emplace<component::name>(cubes[i], "cubematrix");
    }

    registry.sort<component::mesh>([](const entt::entity lhs, const entt::entity rhs) { return lhs < rhs; });
    registry.sort<component::transform, component::mesh>();
    registry.sort<component::transform, component::motion>();
}

void scene::loadModel(entt::entity entity, std::string fileName, uint32_t meshId)
{
    Assimp::Importer importer;

    std::vector<uint32_t> indices;
    std::vector<glm::vec3> vertexNormals;

    // Needs to have aiProcess_FlipWindingOrder ENABLED!!!
    // assimp defaults to CW winding order (and normal calculation) while Vulkan has Y axis inverted causing
    // normals to be inverted. Proper setting for vulkan renderer in such situation are:
    // rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;
    // rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;
    const aiScene *aiScene =
        importer.ReadFile(fileName, aiProcess_Triangulate | aiProcess_FlipWindingOrder | aiProcess_JoinIdenticalVertices);

    if (aiScene == nullptr || meshId >= aiScene->mNumMeshes)
    {
        SPDLOG_ERROR("[Scene] Failed to load model {} (meshId={}). Error: {}", fileName, meshId,
                     aiScene == nullptr ? importer.GetErrorString() : "meshId out of range");
        throw std::runtime_error("IO error");
    }

    const aiMesh *loadedMesh = aiScene->mMeshes[meshId];
    SPDLOG_INFO("[Scene] Loaded {} model. Meshes: {}, vertices: {}", fileName, aiScene->mNumMeshes, loadedMesh->mNumVertices);

    indices.reserve(static_cast<size_t>(loadedMesh->mNumFaces) * 3);
    for (uint32_t i = 0; i < loadedMesh->mNumFaces; ++i)
    {
        const aiFace &face = loadedMesh->mFaces[i];
        if (face.mNumIndices != 3)
            continue;

        indices.push_back(face.mIndices[0]);
        indices.push_back(face.mIndices[1]);
        indices.push_back(face.mIndices[2]);
    }

    vertexNormals.reserve(loadedMesh->mNumVertices);
    if (loadedMesh->HasNormals())
    {
        for (uint32_t i = 0; i < loadedMesh->mNumVertices; ++i)
        {
            const aiVector3D &n = loadedMesh->mNormals[i];
            vertexNormals.emplace_back(n.x, n.y, n.z);
        }
    }
    else
    {
        SPDLOG_WARN("[Scene] Model {} (meshId={}) has no normals - using default up vector", fileName, meshId);
        vertexNormals.assign(loadedMesh->mNumVertices, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    const glm::vec3 *pVertices = reinterpret_cast<const glm::vec3 *>(loadedMesh->mVertices);
    const uint32_t nVertices = loadedMesh->mNumVertices;

    auto &meshComp = registry.get<component::mesh>(entity);
    meshComp.vertices.assign(pVertices, pVertices + nVertices);
    meshComp.nVertices = nVertices;
    meshComp.nIndices = static_cast<uint32_t>(indices.size());
    meshComp.nFaces = meshComp.nIndices / 3;
    meshComp.indices = std::move(indices);
    meshComp.normals = std::move(vertexNormals);
    auto view = registry.view<component::transform, component::motion>();
}

void scene::update(float deltaTime)
{
    updateTransformMatrices(deltaTime);
    updateUniformBuffer();
}

void scene::updateTransformMatrices(float dt)
{
    using namespace DirectX;
    ZoneScoped;

    auto view = registry.view<component::transform, component::motion>();

    // load dt to all components of vector
    XMVECTOR dtVec = XMVectorReplicate(dt);

    for (auto &entity : view)
    {
        auto &transform = view.get<component::transform>(entity);
        auto &motion = view.get<component::motion>(entity);

        XMVECTOR motVelocity = XMLoadFloat4(&motion.velocity);
        XMVECTOR translation = XMLoadFloat4(&transform.position);
        XMVECTOR translationResult = XMVectorMultiplyAdd(motVelocity, dtVec, translation);
        XMStoreFloat4A(&transform.position, translationResult);

        XMVECTOR motRotation = XMLoadFloat4(&motion.rotation);
        XMVECTOR rotation = XMLoadFloat4(&transform.rotation);
        XMVECTOR rotationResult = XMVectorMultiplyAdd(motRotation, dtVec, rotation);
        XMStoreFloat4A(&transform.rotation, rotationResult);

        if (transform.matrixIndex >= hostTransformMatrixBuffer.size())
            continue;

        XMVECTOR scale = XMLoadFloat4(&transform.scale);

        // Not necessary to use translation matrix, just set last row to translation vector
        // XMMATRIX translationMatrix = XMMatrixTranslationFromVector(translationResult);
        XMMATRIX rotationMatrix = XMMatrixRotationRollPitchYawFromVector(rotationResult);

        XMMATRIX scaleMatrix = XMMatrixScalingFromVector(scale);

        // XMMATRIX result = XMMatrixMultiply(XMMatrixMultiply(rotationMatrix, scaleMatrix), translationMatrix);
        // It is faster to just set last row to translation vector
        XMMATRIX result = XMMatrixMultiply(rotationMatrix, scaleMatrix);
        result.r[3] = XMVectorSetW(translationResult, 1.0f);

        XMStoreFloat4x4A(reinterpret_cast<XMFLOAT4X4A *>(&hostTransformMatrixBuffer[transform.matrixIndex]), result);
    }
}

void scene::prepareFrameData()
{
    using namespace DirectX;
    ZoneScoped;
    auto view = registry.view<component::mesh, component::transform>();

    uint32_t totVertices = 0;
    uint32_t totIndices = 0;

    size_t totEntities = {0};

    for (auto entity : view)
    {
        auto &mesh = view.get<component::mesh>(entity);
        totVertices += mesh.nVertices;
        totIndices += mesh.nIndices;
        totEntities++;
    }

    vertexBufferOffsets.clear();
    indexBufferOffsets.clear();
    hostVertexBuffer.clear();
    hostVertexNormalBuffer.clear();
    hostIndexBuffer.clear();

    hostTransformMatrixBuffer.resize(totEntities);
    vertexBufferOffsets.reserve(totEntities);
    indexBufferOffsets.reserve(totEntities);
    hostVertexBuffer.reserve(totVertices);
    hostVertexNormalBuffer.reserve(totVertices);
    hostIndexBuffer.reserve(totIndices);

    uint32_t nextMatrixIndex = 0;

    for (auto entity : view)
    {
        auto &mesh = view.get<component::mesh>(entity);
        auto &transform = view.get<component::transform>(entity);

        transform.matrixIndex = nextMatrixIndex++;
        XMStoreFloat4x4A(reinterpret_cast<XMFLOAT4X4A *>(&hostTransformMatrixBuffer[transform.matrixIndex]),
                         buildTransformMatrix(transform));

        vertexBufferOffsets.emplace_back(static_cast<uint32_t>(hostVertexBuffer.size()));
        indexBufferOffsets.emplace_back(static_cast<uint32_t>(hostIndexBuffer.size()));

        hostVertexBuffer.insert(hostVertexBuffer.end(), mesh.vertices.begin(), mesh.vertices.end());
        hostVertexNormalBuffer.insert(hostVertexNormalBuffer.end(), mesh.normals.begin(), mesh.normals.end());
        hostIndexBuffer.insert(hostIndexBuffer.end(), mesh.indices.begin(), mesh.indices.end());
    }
    SPDLOG_TRACE("[Scene] Frame data prepared");
    SPDLOG_INFO("[Scene] Total in vectors: totV={}, totN={}, totI={}", hostVertexBuffer.size(), hostVertexNormalBuffer.size(),
                hostIndexBuffer.size());
}

void scene::updateUniformBuffer()
{
    ZoneScoped;

    // ubo.model = tr.transformMatrix;
    ubo.view = mainCamera.getViewMatrix();
    ubo.proj = mainCamera.getProjMatrix();
    ubo.normal = ubo.model;
    // ubo.normal = glm::inverse(glm::transpose(tr.transformMatrix));
    // ubo.lightPos += glm::vec3(0.f, -0.005f, 0.02f);
    ubo.viewPos = mainCamera.getPosition();
}

std::vector<glm::vec3> &scene::getVertexLump()
{
    return hostVertexBuffer;
}

std::vector<glm::vec3> &scene::getNormalLump()
{
    return hostVertexNormalBuffer;
}

std::vector<uint32_t> &scene::getIndexLump()
{
    return hostIndexBuffer;
}

std::vector<glm::uint32_t> &scene::getVertexOffsets()
{
    return vertexBufferOffsets;
}

std::vector<glm::uint32_t> &scene::getIndexOffsets()
{
    return indexBufferOffsets;
}

std::vector<DirectX::XMMATRIX> &scene::getTransformMatricesLump()
{
    return hostTransformMatrixBuffer;
}
