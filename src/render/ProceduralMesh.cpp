#include "render/ProceduralMesh.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include "raymath.h"
#include "core/MathUtils.hpp"

namespace ec {

void MeshData::Clear() {
    positions.clear();
    normals.clear();
    uvs.clear();
    matParams.clear();
    colors.clear();
    indices.clear();
    subMeshes.clear();
}

void MeshData::ApplyMaterial(MaterialSpec spec) {
    matParams.assign(positions.size(), {spec.metallic, spec.roughness});
}

void MeshData::Append(const MeshData& other,
                      const Matrix& transform,
                      const std::string& tagName,
                      const MaterialSpec* overrideMat,
                      const Color* overrideTint) {
    if (other.positions.empty() || other.indices.empty()) return;
    if (positions.size() + other.positions.size() > 65535u) return; // uint16 index safety

    const uint16_t baseVertex = static_cast<uint16_t>(positions.size());
    const uint32_t startIdx   = static_cast<uint32_t>(indices.size());
    const Matrix normalMat    = MatrixTranspose(MatrixInvert(transform));
    const Vector3 normalOrig  = Vector3Transform({0.0f, 0.0f, 0.0f}, normalMat);

    positions.reserve(positions.size() + other.positions.size());
    normals.reserve(normals.size() + other.normals.size());
    uvs.reserve(uvs.size() + other.uvs.size());
    matParams.reserve(matParams.size() + other.positions.size());
    colors.reserve(colors.size() + other.colors.size());
    indices.reserve(indices.size() + other.indices.size());

    MaterialSpec tagMat = overrideMat ? *overrideMat : MaterialSpec{};
    if (!overrideMat && !other.matParams.empty()) {
        tagMat.metallic  = other.matParams[0].x;
        tagMat.roughness = other.matParams[0].y;
    }

    for (size_t i = 0; i < other.positions.size(); ++i) {
        positions.push_back(Vector3Transform(other.positions[i], transform));

        Vector3 n = (i < other.normals.size()) ? other.normals[i] : Vector3{0.0f, 1.0f, 0.0f};
        n = Vector3Transform(n, normalMat);
        n = SafeNormalize({n.x - normalOrig.x, n.y - normalOrig.y, n.z - normalOrig.z});
        normals.push_back(n);

        uvs.push_back((i < other.uvs.size()) ? other.uvs[i] : Vector2{0.5f, 0.5f});

        if (overrideMat) {
            matParams.push_back({overrideMat->metallic, overrideMat->roughness});
        } else if (i < other.matParams.size()) {
            matParams.push_back(other.matParams[i]);
        } else {
            matParams.push_back({0.08f, 0.56f});
        }

        if (overrideTint) {
            colors.push_back(*overrideTint);
        } else {
            colors.push_back((i < other.colors.size()) ? other.colors[i] : WHITE);
        }
    }

    for (uint16_t idx : other.indices) {
        indices.push_back(static_cast<uint16_t>(baseVertex + idx));
    }

    SubMeshTag tag{};
    tag.name       = tagName;
    tag.indexStart = startIdx;
    tag.indexCount = static_cast<uint32_t>(other.indices.size());
    tag.material   = tagMat;
    subMeshes.push_back(std::move(tag));
}

void MeshData::RecalculateSmoothNormals() {
    normals.assign(positions.size(), {0.0f, 0.0f, 0.0f});
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint16_t i0 = indices[i + 0];
        const uint16_t i1 = indices[i + 1];
        const uint16_t i2 = indices[i + 2];
        if (i0 >= positions.size() || i1 >= positions.size() || i2 >= positions.size()) continue;
        const Vector3 e1 = Vector3Subtract(positions[i1], positions[i0]);
        const Vector3 e2 = Vector3Subtract(positions[i2], positions[i0]);
        const Vector3 fn = Vector3CrossProduct(e1, e2); // Area-weighted face normal
        normals[i0] = Vector3Add(normals[i0], fn);
        normals[i1] = Vector3Add(normals[i1], fn);
        normals[i2] = Vector3Add(normals[i2], fn);
    }
    for (Vector3& n : normals) {
        n = SafeNormalize(n, {0.0f, 1.0f, 0.0f});
    }
}

bool MeshData::ValidateGeometry(float normalTolerance) const {
    if (positions.empty() || indices.empty()) return false;
    if (normals.size() != positions.size()) return false;
    if (matParams.size() != positions.size()) return false;
    if (indices.size() % 3 != 0) return false;
    for (uint16_t idx : indices) {
        if (idx >= positions.size()) return false;
    }
    for (size_t i = 0; i < positions.size(); ++i) {
        const Vector3& p = positions[i];
        const Vector3& n = normals[i];
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
        if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) return false;
        const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (std::fabs(len - 1.0f) > normalTolerance) return false;
        if (matParams[i].x < 0.0f || matParams[i].x > 1.0f ||
            matParams[i].y < 0.0f || matParams[i].y > 1.0f) return false;
    }
    return true;
}

Mesh MeshData::UploadToRaylibMesh() const {
    Mesh mesh{};
    if (positions.empty() || indices.empty()) return mesh;

    const int vCount = static_cast<int>(positions.size());
    const int tCount = static_cast<int>(indices.size() / 3);
    mesh.vertexCount   = vCount;
    mesh.triangleCount = tCount;

    mesh.vertices   = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 3) * sizeof(float)));
    mesh.normals    = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 3) * sizeof(float)));
    mesh.texcoords  = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 2) * sizeof(float)));
    mesh.texcoords2 = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 2) * sizeof(float)));
    mesh.colors     = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(vCount * 4) * sizeof(unsigned char)));
    mesh.indices    = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(tCount * 3) * sizeof(unsigned short)));

    for (int i = 0; i < vCount; ++i) {
        const size_t si = static_cast<size_t>(i);
        mesh.vertices[i * 3 + 0] = positions[si].x;
        mesh.vertices[i * 3 + 1] = positions[si].y;
        mesh.vertices[i * 3 + 2] = positions[si].z;

        const Vector3 n = (si < normals.size()) ? normals[si] : Vector3{0.0f, 1.0f, 0.0f};
        mesh.normals[i * 3 + 0] = n.x;
        mesh.normals[i * 3 + 1] = n.y;
        mesh.normals[i * 3 + 2] = n.z;

        const Vector2 uv = (si < uvs.size()) ? uvs[si] : Vector2{0.5f, 0.5f};
        mesh.texcoords[i * 2 + 0] = uv.x;
        mesh.texcoords[i * 2 + 1] = uv.y;

        // Per-vertex metallic/roughness packed into secondary UV attribute (texcoords2)
        const Vector2 mp = (si < matParams.size()) ? matParams[si] : Vector2{0.08f, 0.56f};
        mesh.texcoords2[i * 2 + 0] = mp.x;
        mesh.texcoords2[i * 2 + 1] = mp.y;

        const Color c = (si < colors.size()) ? colors[si] : WHITE;
        mesh.colors[i * 4 + 0] = c.r;
        mesh.colors[i * 4 + 1] = c.g;
        mesh.colors[i * 4 + 2] = c.b;
        mesh.colors[i * 4 + 3] = c.a;
    }

    for (int i = 0; i < tCount * 3; ++i) {
        mesh.indices[i] = indices[static_cast<size_t>(i)];
    }

    UploadMesh(&mesh, false);
    return mesh;
}

namespace ProceduralMesh {

namespace {

inline float SignedPow(float v, float e) {
    const float s = (v < 0.0f) ? -1.0f : 1.0f;
    return s * std::pow(std::fabs(v), e);
}

inline uint64_t EdgeKey(uint32_t a, uint32_t b) {
    if (a > b) std::swap(a, b);
    return (static_cast<uint64_t>(a) << 32) | static_cast<uint64_t>(b);
}

struct EdgeInfo {
    uint32_t midpointIndex = 0;
    uint32_t oppA = 0;
    uint32_t oppB = 0;
    int faceCount = 0;
};

} // namespace

MeshData BuildLoopIcosphere(float radius, int subdivisions, Color color,
                            MaterialSpec mat, const SculptFn& sculpt) {
    // Support up to 4 Loop subdivisions (5,120 tris, 2,562 verts — safely < uint16 max)
    subdivisions = std::clamp(subdivisions, 0, 4);
    const float t = (1.0f + std::sqrt(5.0f)) * 0.5f;

    std::vector<Vector3> verts = {
        SafeNormalize({-1.0f,  t,  0.0f}), SafeNormalize({ 1.0f,  t,  0.0f}),
        SafeNormalize({-1.0f, -t,  0.0f}), SafeNormalize({ 1.0f, -t,  0.0f}),
        SafeNormalize({ 0.0f, -1.0f,  t}), SafeNormalize({ 0.0f,  1.0f,  t}),
        SafeNormalize({ 0.0f, -1.0f, -t}), SafeNormalize({ 0.0f,  1.0f, -t}),
        SafeNormalize({ t,  0.0f, -1.0f}), SafeNormalize({ t,  0.0f,  1.0f}),
        SafeNormalize({-t,  0.0f, -1.0f}), SafeNormalize({-t,  0.0f,  1.0f})
    };

    std::vector<uint16_t> tris = {
        0,11,5,  0,5,1,   0,1,7,   0,7,10,  0,10,11,
        1,5,9,   5,11,4,  11,10,2, 10,7,6,  7,1,8,
        3,9,4,   3,4,2,   3,2,6,   3,6,8,   3,8,9,
        4,9,5,   2,4,11,  6,2,10,  8,6,7,   9,8,1
    };

    for (int s = 0; s < subdivisions; ++s) {
        std::unordered_map<uint64_t, EdgeInfo> edgeMap;
        edgeMap.reserve(tris.size() * 2);
        std::vector<std::vector<uint32_t>> adj(verts.size());

        auto registerEdge = [&](uint32_t a, uint32_t b, uint32_t opp) {
            const uint64_t key = EdgeKey(a, b);
            auto it = edgeMap.find(key);
            if (it == edgeMap.end()) {
                EdgeInfo info{};
                info.oppA = opp;
                info.faceCount = 1;
                edgeMap.emplace(key, info);
                adj[a].push_back(b);
                adj[b].push_back(a);
            } else {
                it->second.oppB = opp;
                it->second.faceCount += 1;
            }
        };

        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
            const uint32_t i0 = tris[i + 0];
            const uint32_t i1 = tris[i + 1];
            const uint32_t i2 = tris[i + 2];
            registerEdge(i0, i1, i2);
            registerEdge(i1, i2, i0);
            registerEdge(i2, i0, i1);
        }

        // Loop even-vertex valence relaxation
        std::vector<Vector3> newVerts(verts.size());
        for (size_t v = 0; v < verts.size(); ++v) {
            const auto& nb = adj[v];
            const size_t n = nb.size();
            if (n < 3) {
                newVerts[v] = verts[v];
                continue;
            }
            const float beta = (n == 3) ? (3.0f / 16.0f) : (3.0f / (8.0f * static_cast<float>(n)));
            Vector3 sum{0.0f, 0.0f, 0.0f};
            for (uint32_t ni : nb) sum = Vector3Add(sum, verts[ni]);
            const float selfW = 1.0f - static_cast<float>(n) * beta;
            newVerts[v] = SafeNormalize(Vector3Add(Vector3Scale(verts[v], selfW), Vector3Scale(sum, beta)));
        }

        // Loop odd edge-midpoint rule: 3/8*(a+b) + 1/8*(oppA+oppB)
        for (auto& kv : edgeMap) {
            const uint32_t a = static_cast<uint32_t>(kv.first >> 32);
            const uint32_t b = static_cast<uint32_t>(kv.first & 0xFFFFFFFFu);
            Vector3 oddPos;
            if (kv.second.faceCount >= 2) {
                const Vector3 ab = Vector3Scale(Vector3Add(verts[a], verts[b]), 3.0f / 8.0f);
                const Vector3 oo = Vector3Scale(Vector3Add(verts[kv.second.oppA], verts[kv.second.oppB]), 1.0f / 8.0f);
                oddPos = SafeNormalize(Vector3Add(ab, oo));
            } else {
                oddPos = SafeNormalize(Vector3Scale(Vector3Add(verts[a], verts[b]), 0.5f));
            }
            kv.second.midpointIndex = static_cast<uint32_t>(newVerts.size());
            newVerts.push_back(oddPos);
        }

        std::vector<uint16_t> newTris;
        newTris.reserve(tris.size() * 4);
        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
            const uint16_t i0 = tris[i + 0];
            const uint16_t i1 = tris[i + 1];
            const uint16_t i2 = tris[i + 2];
            const uint16_t m01 = static_cast<uint16_t>(edgeMap[EdgeKey(i0, i1)].midpointIndex);
            const uint16_t m12 = static_cast<uint16_t>(edgeMap[EdgeKey(i1, i2)].midpointIndex);
            const uint16_t m20 = static_cast<uint16_t>(edgeMap[EdgeKey(i2, i0)].midpointIndex);

            newTris.push_back(i0);  newTris.push_back(m01); newTris.push_back(m20);
            newTris.push_back(i1);  newTris.push_back(m12); newTris.push_back(m01);
            newTris.push_back(i2);  newTris.push_back(m20); newTris.push_back(m12);
            newTris.push_back(m01); newTris.push_back(m12); newTris.push_back(m20);
        }

        verts.swap(newVerts);
        tris.swap(newTris);
    }

    MeshData out;
    out.positions.reserve(verts.size());
    out.normals.reserve(verts.size());
    out.uvs.reserve(verts.size());
    out.matParams.reserve(verts.size());
    out.colors.reserve(verts.size());
    out.indices = std::move(tris);

    for (const Vector3& dir : verts) {
        const Vector3 unit = SafeNormalize(dir);
        const Vector3 p = sculpt ? sculpt(unit, radius) : Vector3Scale(unit, radius);
        out.positions.push_back(p);
        out.normals.push_back(unit);
        const float u = 0.5f + std::atan2(unit.x, unit.z) / kTwoPi;
        const float v = 0.5f - std::asin(ClampF(unit.y, -1.0f, 1.0f)) / kPi;
        out.uvs.push_back({u, v});
        out.matParams.push_back({mat.metallic, mat.roughness});
        out.colors.push_back(color);
    }

    if (sculpt) {
        out.RecalculateSmoothNormals();
    }
    return out;
}

MeshData BuildSuperellipsoid(float rx, float ry, float rz, float e1, float e2,
                             int slices, int stacks, Color color, MaterialSpec mat) {
    slices = std::max(slices, 8);
    stacks = std::max(stacks, 6);
    e1 = std::max(e1, 0.15f);
    e2 = std::max(e2, 0.15f);

    MeshData out;
    const size_t vCount = static_cast<size_t>((stacks + 1) * (slices + 1));
    out.positions.reserve(vCount);
    out.normals.reserve(vCount);
    out.uvs.reserve(vCount);
    out.matParams.reserve(vCount);
    out.colors.reserve(vCount);

    for (int i = 0; i <= stacks; ++i) {
        const float v = static_cast<float>(i) / static_cast<float>(stacks);
        const float phi = -kPi * 0.5f + v * kPi;
        const float cp = std::cos(phi);
        const float sp = std::sin(phi);

        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float theta = -kPi + u * kTwoPi;
            const float ct = std::cos(theta);
            const float st = std::sin(theta);

            const float x = rx * SignedPow(cp, e1) * SignedPow(ct, e2);
            const float y = ry * SignedPow(sp, e1);
            const float z = rz * SignedPow(cp, e1) * SignedPow(st, e2);

            const float nx = (1.0f / std::max(rx, 0.001f)) * SignedPow(cp, 2.0f - e1) * SignedPow(ct, 2.0f - e2);
            const float ny = (1.0f / std::max(ry, 0.001f)) * SignedPow(sp, 2.0f - e1);
            const float nz = (1.0f / std::max(rz, 0.001f)) * SignedPow(cp, 2.0f - e1) * SignedPow(st, 2.0f - e2);

            out.positions.push_back({x, y, z});
            out.normals.push_back(SafeNormalize({nx, ny, nz}, {0.0f, (sp >= 0.0f ? 1.0f : -1.0f), 0.0f}));
            out.uvs.push_back({u, 1.0f - v});
            out.matParams.push_back({mat.metallic, mat.roughness});
            out.colors.push_back(color);
        }
    }

    const int stride = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint16_t a = static_cast<uint16_t>(i * stride + j);
            const uint16_t b = static_cast<uint16_t>((i + 1) * stride + j);
            const uint16_t c = static_cast<uint16_t>((i + 1) * stride + (j + 1));
            const uint16_t d = static_cast<uint16_t>(i * stride + (j + 1));
            out.indices.push_back(a); out.indices.push_back(d); out.indices.push_back(c);
            out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(b);
        }
    }
    return out;
}

MeshData BuildTaperedCapsule(float rBottom, float rTop, float height,
                             int slices, int rings, Color color, MaterialSpec mat) {
    slices = std::max(slices, 12);
    rings  = std::max(rings, 2);
    const float halfH = std::max(height * 0.5f, 0.0f);
    const int capRings = std::max(rings, 6);

    std::vector<Vector2> profile;
    for (int i = 0; i <= capRings; ++i) {
        const float a = -kPi * 0.5f + (static_cast<float>(i) / static_cast<float>(capRings)) * (kPi * 0.5f);
        profile.push_back({std::max(0.0005f, std::cos(a) * rBottom), -halfH + std::sin(a) * rBottom});
    }
    for (int i = 1; i < rings; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(rings);
        profile.push_back({LerpF(rBottom, rTop, t), LerpF(-halfH, halfH, t)});
    }
    for (int i = 0; i <= capRings; ++i) {
        const float a = (static_cast<float>(i) / static_cast<float>(capRings)) * (kPi * 0.5f);
        profile.push_back({std::max(0.0005f, std::cos(a) * rTop), halfH + std::sin(a) * rTop});
    }

    MeshData out;
    const int rows = static_cast<int>(profile.size());
    for (int i = 0; i < rows; ++i) {
        const float r = profile[static_cast<size_t>(i)].x;
        const float y = profile[static_cast<size_t>(i)].y;

        Vector2 tangent;
        if (i == 0) tangent = {1.0f, 0.0f};
        else if (i == rows - 1) tangent = {-1.0f, 0.0f};
        else {
            const Vector2 prev = profile[static_cast<size_t>(i - 1)];
            const Vector2 next = profile[static_cast<size_t>(i + 1)];
            tangent = {next.x - prev.x, next.y - prev.y};
        }
        const float len = std::max(std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y), 1e-5f);
        const float nr =  tangent.y / len;
        const float ny = -tangent.x / len;
        const float v = static_cast<float>(i) / static_cast<float>(rows - 1);

        for (int j = 0; j <= slices; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(slices);
            const float theta = u * kTwoPi;
            const float ct = std::cos(theta);
            const float st = std::sin(theta);

            out.positions.push_back({r * ct, y, r * st});
            out.normals.push_back(SafeNormalize({nr * ct, ny, nr * st}, {0.0f, (i < rows / 2 ? -1.0f : 1.0f), 0.0f}));
            out.uvs.push_back({u, 1.0f - v});
            out.matParams.push_back({mat.metallic, mat.roughness});
            out.colors.push_back(color);
        }
    }

    const int stride = slices + 1;
    for (int i = 0; i < rows - 1; ++i) {
        for (int j = 0; j < slices; ++j) {
            const uint16_t a = static_cast<uint16_t>(i * stride + j);
            const uint16_t b = static_cast<uint16_t>((i + 1) * stride + j);
            const uint16_t c = static_cast<uint16_t>((i + 1) * stride + (j + 1));
            const uint16_t d = static_cast<uint16_t>(i * stride + (j + 1));
            out.indices.push_back(a); out.indices.push_back(d); out.indices.push_back(c);
            out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(b);
        }
    }
    return out;
}

MeshData BuildLatheCatmullRom(const std::vector<Vector2>& profile,
                              int radialSegs, int samplesPerSeg, Color color, MaterialSpec mat) {
    MeshData out;
    if (profile.size() < 2) return out;
    // High-smoothness lathe profiles (32-48 radial segments typical)
    radialSegs = std::clamp(radialSegs, 12, 64);
    samplesPerSeg = std::max(samplesPerSeg, 3);

    std::vector<Vector2> sampledPts;
    std::vector<Vector2> sampledTan;

    const int n = static_cast<int>(profile.size());
    for (int i = 0; i < n - 1; ++i) {
        const Vector2 p0 = profile[static_cast<size_t>(std::max(0, i - 1))];
        const Vector2 p1 = profile[static_cast<size_t>(i)];
        const Vector2 p2 = profile[static_cast<size_t>(i + 1)];
        const Vector2 p3 = profile[static_cast<size_t>(std::min(n - 1, i + 2))];

        const int steps = (i == n - 2) ? (samplesPerSeg + 1) : samplesPerSeg;
        for (int s = 0; s < steps; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(samplesPerSeg);
            Vector2 pt = EvalCatmullRom(p0, p1, p2, p3, t);
            pt.x = std::max(0.0005f, pt.x);
            sampledPts.push_back(pt);
            sampledTan.push_back(EvalCatmullRomTangent(p0, p1, p2, p3, t));
        }
    }

    const int rows = static_cast<int>(sampledPts.size());
    for (int i = 0; i < rows; ++i) {
        const float r = sampledPts[static_cast<size_t>(i)].x;
        const float y = sampledPts[static_cast<size_t>(i)].y;
        const Vector2 tan = sampledTan[static_cast<size_t>(i)];
        const float len = std::max(std::sqrt(tan.x * tan.x + tan.y * tan.y), 1e-5f);
        const float nr =  tan.y / len;
        const float ny = -tan.x / len;
        const float v = static_cast<float>(i) / static_cast<float>(std::max(1, rows - 1));

        for (int j = 0; j <= radialSegs; ++j) {
            const float u = static_cast<float>(j) / static_cast<float>(radialSegs);
            const float theta = u * kTwoPi;
            const float ct = std::cos(theta);
            const float st = std::sin(theta);

            out.positions.push_back({r * ct, y, r * st});
            out.normals.push_back(SafeNormalize({nr * ct, ny, nr * st}, {ct, 0.0f, st}));
            out.uvs.push_back({u, 1.0f - v});
            out.matParams.push_back({mat.metallic, mat.roughness});
            out.colors.push_back(color);
        }
    }

    const int stride = radialSegs + 1;
    for (int i = 0; i < rows - 1; ++i) {
        for (int j = 0; j < radialSegs; ++j) {
            const uint16_t a = static_cast<uint16_t>(i * stride + j);
            const uint16_t b = static_cast<uint16_t>((i + 1) * stride + j);
            const uint16_t c = static_cast<uint16_t>((i + 1) * stride + (j + 1));
            const uint16_t d = static_cast<uint16_t>(i * stride + (j + 1));
            out.indices.push_back(a); out.indices.push_back(d); out.indices.push_back(c);
            out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(b);
        }
    }
    return out;
}

MeshData BuildCubicBezierPatch(const Vector3 ctrl[4][4], int segsU, int segsV,
                               float thickness, Color color, MaterialSpec mat) {
    segsU = std::max(segsU, 4);
    segsV = std::max(segsV, 4);
    const float halfT = std::max(thickness * 0.5f, 0.0f);

    MeshData out;
    const int stride = segsV + 1;

    // Front face
    for (int i = 0; i <= segsU; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(segsU);
        for (int j = 0; j <= segsV; ++j) {
            const float v = static_cast<float>(j) / static_cast<float>(segsV);
            const Vector3 p = EvalBicubicBezierPatch(ctrl, u, v);
            const Vector3 n = EvalBicubicBezierNormal(ctrl, u, v);
            out.positions.push_back(MulAdd(p, n, halfT));
            out.normals.push_back(n);
            out.uvs.push_back({v, u});
            out.matParams.push_back({mat.metallic, mat.roughness});
            out.colors.push_back(color);
        }
    }
    for (int i = 0; i < segsU; ++i) {
        for (int j = 0; j < segsV; ++j) {
            const uint16_t a = static_cast<uint16_t>(i * stride + j);
            const uint16_t b = static_cast<uint16_t>((i + 1) * stride + j);
            const uint16_t c = static_cast<uint16_t>((i + 1) * stride + (j + 1));
            const uint16_t d = static_cast<uint16_t>(i * stride + (j + 1));
            out.indices.push_back(a); out.indices.push_back(b); out.indices.push_back(c);
            out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(d);
        }
    }

    // Back face + stitched perimeter for watertight cloth/wing silhouettes
    if (halfT > 0.0005f) {
        const uint16_t backBase = static_cast<uint16_t>(out.positions.size());
        const Color backCol = ScaleColor(color, 0.88f);
        for (int i = 0; i <= segsU; ++i) {
            const float u = static_cast<float>(i) / static_cast<float>(segsU);
            for (int j = 0; j <= segsV; ++j) {
                const float v = static_cast<float>(j) / static_cast<float>(segsV);
                const Vector3 p = EvalBicubicBezierPatch(ctrl, u, v);
                const Vector3 n = EvalBicubicBezierNormal(ctrl, u, v);
                out.positions.push_back(MulAdd(p, n, -halfT));
                out.normals.push_back({-n.x, -n.y, -n.z});
                out.uvs.push_back({v, u});
                out.matParams.push_back({mat.metallic, mat.roughness});
                out.colors.push_back(backCol);
            }
        }
        for (int i = 0; i < segsU; ++i) {
            for (int j = 0; j < segsV; ++j) {
                const uint16_t a = static_cast<uint16_t>(backBase + i * stride + j);
                const uint16_t b = static_cast<uint16_t>(backBase + (i + 1) * stride + j);
                const uint16_t c = static_cast<uint16_t>(backBase + (i + 1) * stride + (j + 1));
                const uint16_t d = static_cast<uint16_t>(backBase + i * stride + (j + 1));
                out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(b);
                out.indices.push_back(a); out.indices.push_back(d); out.indices.push_back(c);
            }
        }

        auto stitch = [&](uint16_t f0, uint16_t f1, uint16_t b0, uint16_t b1) {
            out.indices.push_back(f0); out.indices.push_back(b0); out.indices.push_back(b1);
            out.indices.push_back(f0); out.indices.push_back(b1); out.indices.push_back(f1);
        };
        for (int j = 0; j < segsV; ++j) {
            stitch(static_cast<uint16_t>(j), static_cast<uint16_t>(j + 1),
                   static_cast<uint16_t>(backBase + j), static_cast<uint16_t>(backBase + j + 1));
            const uint16_t r0 = static_cast<uint16_t>(segsU * stride + j);
            stitch(static_cast<uint16_t>(r0 + 1), r0,
                   static_cast<uint16_t>(backBase + r0 + 1), static_cast<uint16_t>(backBase + r0));
        }
        for (int i = 0; i < segsU; ++i) {
            const uint16_t l0 = static_cast<uint16_t>(i * stride);
            const uint16_t l1 = static_cast<uint16_t>((i + 1) * stride);
            stitch(l1, l0, static_cast<uint16_t>(backBase + l1), static_cast<uint16_t>(backBase + l0));
            const uint16_t rr0 = static_cast<uint16_t>(i * stride + segsV);
            const uint16_t rr1 = static_cast<uint16_t>((i + 1) * stride + segsV);
            stitch(rr0, rr1, static_cast<uint16_t>(backBase + rr0), static_cast<uint16_t>(backBase + rr1));
        }
    }
    return out;
}

MeshData BuildBeveledBox(float width, float height, float depth, float bevel, Color color, MaterialSpec mat) {
    const float b = ClampF(bevel, 0.08f, 0.45f);
    return BuildSuperellipsoid(width * 0.5f, height * 0.5f, depth * 0.5f, b, b, 20, 14, color, mat);
}

MeshData BuildSwordBlade(float length, float baseWidth, float thickness,
                         Color bladeColor, Color edgeColor, MaterialSpec mat) {
    MeshData out;
    const int segs = 10;
    const int ringVerts = 5;

    for (int i = 0; i <= segs; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(segs);
        const float y = t * length;
        float w = baseWidth * (1.0f - t * 0.16f);
        if (t > 0.72f) {
            const float tipT = (t - 0.72f) / 0.28f;
            w = baseWidth * 0.88f * (1.0f - tipT * tipT);
        }
        w = std::max(w, 0.004f);
        const float th = std::max(thickness * (1.0f - t * 0.55f), 0.004f);

        const Vector3 ring[5] = {
            { 0.0f, y,  th},
            { w,    y, 0.0f},
            { 0.0f, y, -th},
            {-w,    y, 0.0f},
            { 0.0f, y,  th}
        };
        const Color rCol[5] = {bladeColor, edgeColor, bladeColor, edgeColor, bladeColor};
        for (int j = 0; j < ringVerts; ++j) {
            out.positions.push_back(ring[j]);
            out.normals.push_back({0.0f, 0.0f, 1.0f});
            out.uvs.push_back({static_cast<float>(j) / 4.0f, t});
            out.matParams.push_back({mat.metallic, mat.roughness});
            out.colors.push_back(rCol[j]);
        }
    }

    for (int i = 0; i < segs; ++i) {
        for (int j = 0; j < 4; ++j) {
            const uint16_t a = static_cast<uint16_t>(i * ringVerts + j);
            const uint16_t b = static_cast<uint16_t>((i + 1) * ringVerts + j);
            const uint16_t c = static_cast<uint16_t>((i + 1) * ringVerts + (j + 1));
            const uint16_t d = static_cast<uint16_t>(i * ringVerts + (j + 1));
            out.indices.push_back(a); out.indices.push_back(d); out.indices.push_back(c);
            out.indices.push_back(a); out.indices.push_back(c); out.indices.push_back(b);
        }
    }
    out.RecalculateSmoothNormals();
    return out;
}

Texture2D CreateWhitePixelTexture() {
    Image img = GenImageColor(4, 4, WHITE);
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}

Texture2D CreateChibiFaceTexture(Color irisColor, Color blushColor) {
    const int size = 256;
    Image img = GenImageColor(size, size, {255, 228, 206, 255});

    // Soft rosy chibi cheeks
    const float cyBlush = size * 0.62f;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float dxL = (static_cast<float>(x) - size * 0.25f) / (size * 0.12f);
            const float dxR = (static_cast<float>(x) - size * 0.75f) / (size * 0.12f);
            const float dy  = (static_cast<float>(y) - cyBlush) / (size * 0.07f);
            const float d = std::min(dxL * dxL + dy * dy, dxR * dxR + dy * dy);
            if (d < 1.0f) {
                const float alpha = (1.0f - d) * 0.45f;
                ImageDrawPixel(&img, x, y, LerpColor(GetImageColor(img, x, y), blushColor, alpha));
            }
        }
    }

    // Large glossy anime eyes
    const float eyeX[2] = {size * 0.34f, size * 0.66f};
    const float eyeY = size * 0.48f;
    const float rx = size * 0.095f;
    const float ry = size * 0.128f;

    for (int ei = 0; ei < 2; ++ei) {
        const float ex = eyeX[ei];
        for (int y = static_cast<int>(eyeY - ry - 8); y <= static_cast<int>(eyeY + ry + 6); ++y) {
            for (int x = static_cast<int>(ex - rx - 8); x <= static_cast<int>(ex + rx + 8); ++x) {
                if (x < 0 || x >= size || y < 0 || y >= size) continue;
                const float nx = (static_cast<float>(x) - ex) / rx;
                const float ny = (static_cast<float>(y) - eyeY) / ry;
                const float dist = nx * nx + ny * ny;
                if (dist < 1.0f) {
                    Color px = {250, 248, 254, 255};
                    if (dist < 0.74f) {
                        const float grad = ClampF((ny + 0.7f) / 1.4f, 0.0f, 1.0f);
                        px = LerpColor(ScaleColor(irisColor, 0.42f), irisColor, grad);
                        if (dist < 0.25f) px = {22, 18, 30, 255};
                    }
                    if (ny < -0.58f) px = {40, 28, 38, 255};
                    ImageDrawPixel(&img, x, y, px);
                } else if (dist < 1.24f && ny < -0.1f) {
                    ImageDrawPixel(&img, x, y, {42, 28, 38, 255});
                }
            }
        }
        ImageDrawCircle(&img, static_cast<int>(ex - rx * 0.28f), static_cast<int>(eyeY - ry * 0.30f), 7, WHITE);
        ImageDrawCircle(&img, static_cast<int>(ex + rx * 0.28f), static_cast<int>(eyeY + ry * 0.24f), 3, {255, 250, 235, 255});
    }

    // Gentle cheerful smile & brows
    const int mouthY = static_cast<int>(size * 0.72f);
    for (int x = static_cast<int>(size * 0.43f); x <= static_cast<int>(size * 0.57f); ++x) {
        const float t = (static_cast<float>(x) - size * 0.5f) / (size * 0.07f);
        const int dy = static_cast<int>((1.0f - t * t) * 5.0f);
        ImageDrawCircle(&img, x, mouthY + dy, 2, {122, 62, 64, 255});
    }
    const int browY = static_cast<int>(size * 0.29f);
    for (int x = -18; x <= 18; ++x) {
        ImageDrawCircle(&img, static_cast<int>(eyeX[0]) + x, browY, 3, {72, 48, 42, 255});
        ImageDrawCircle(&img, static_cast<int>(eyeX[1]) + x, browY, 3, {72, 48, 42, 255});
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}

Texture2D CreateMeadowNoiseTexture() {
    const int size = 128;
    Image img = GenImageColor(size, size, WHITE);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const float n = Fbm2D(static_cast<float>(x) * 0.09f, static_cast<float>(y) * 0.09f, 4129u, 3);
            const unsigned char v = static_cast<unsigned char>(ClampF(228.0f + n * 27.0f, 215.0f, 255.0f));
            ImageDrawPixel(&img, x, y, {v, v, v, 255});
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

} // namespace ProceduralMesh

} // namespace ec
