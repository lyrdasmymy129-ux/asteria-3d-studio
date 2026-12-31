#ifndef ASTERIA_GLB_WRITER_H
#define ASTERIA_GLB_WRITER_H

#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

namespace asteria {

inline void padTo4(std::vector<uint8_t>& buf, uint8_t padByte) {
    while (buf.size() % 4 != 0) {
        buf.push_back(padByte);
    }
}

inline void appendBytes(std::vector<uint8_t>& buf, const void* data, size_t size) {
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    buf.insert(buf.end(), ptr, ptr + size);
}

// Writes a valid glTF 2.0 Binary (.glb) containing a heightfield mesh
// with POSITION, NORMAL, TEXCOORD_0, INDICES, and an embedded PNG texture.
inline bool writeGlbFromRgbaHeightfield(
    const std::string& outputPath,
    const uint8_t* rgba,
    int width,
    int height,
    int gridCols,
    int gridRows,
    float depthScale,
    const uint8_t* pngData,
    size_t pngSize
) {
    if (!rgba || width <= 1 || height <= 1 || gridCols < 2 || gridRows < 2) return false;

    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> uvs;
    std::vector<uint32_t> indices;

    const int vertCount = gridCols * gridRows;
    positions.reserve(vertCount * 3);
    normals.reserve(vertCount * 3);
    uvs.reserve(vertCount * 2);

    std::vector<float> heights(vertCount, 0.0f);
    float minX = 1e9f, maxX = -1e9f;
    float minY = 1e9f, maxY = -1e9f;
    float minZ = 1e9f, maxZ = -1e9f;

    for (int r = 0; r < gridRows; ++r) {
        float v = static_cast<float>(r) / static_cast<float>(gridRows - 1);
        int py = std::min(height - 1, static_cast<int>(v * (height - 1)));
        for (int c = 0; c < gridCols; ++c) {
            float u = static_cast<float>(c) / static_cast<float>(gridCols - 1);
            int px = std::min(width - 1, static_cast<int>(u * (width - 1)));
            int idx = (py * width + px) * 4;
            float luma = (0.299f * rgba[idx] + 0.587f * rgba[idx + 1] + 0.114f * rgba[idx + 2]) / 255.0f;
            float z = (luma - 0.5f) * depthScale;
            heights[r * gridCols + c] = z;

            float x = (u - 0.5f) * 2.0f;
            float y = (0.5f - v) * 2.0f * (static_cast<float>(height) / static_cast<float>(width));

            positions.push_back(x);
            positions.push_back(y);
            positions.push_back(z);

            uvs.push_back(u);
            uvs.push_back(v);

            minX = std::min(minX, x); maxX = std::max(maxX, x);
            minY = std::min(minY, y); maxY = std::max(maxY, y);
            minZ = std::min(minZ, z); maxZ = std::max(maxZ, z);
        }
    }

    for (int r = 0; r < gridRows; ++r) {
        for (int c = 0; c < gridCols; ++c) {
            int cL = std::max(0, c - 1);
            int cR = std::min(gridCols - 1, c + 1);
            int rU = std::max(0, r - 1);
            int rD = std::min(gridRows - 1, r + 1);

            float hL = heights[r * gridCols + cL];
            float hR = heights[r * gridCols + cR];
            float hU = heights[rU * gridCols + c];
            float hD = heights[rD * gridCols + c];

            float nx = hL - hR;
            float ny = hD - hU;
            float nz = 2.0f / static_cast<float>(std::max(gridCols, gridRows));
            float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len < 1e-6f) len = 1.0f;

            normals.push_back(nx / len);
            normals.push_back(ny / len);
            normals.push_back(nz / len);
        }
    }

    for (int r = 0; r < gridRows - 1; ++r) {
        for (int c = 0; c < gridCols - 1; ++c) {
            uint32_t i0 = static_cast<uint32_t>(r * gridCols + c);
            uint32_t i1 = i0 + 1;
            uint32_t i2 = static_cast<uint32_t>((r + 1) * gridCols + c);
            uint32_t i3 = i2 + 1;

            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);

            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i3);
        }
    }

    std::vector<uint8_t> bin;
    size_t posOffset = bin.size();
    size_t posSize = positions.size() * sizeof(float);
    appendBytes(bin, positions.data(), posSize);
    padTo4(bin, 0);

    size_t normOffset = bin.size();
    size_t normSize = normals.size() * sizeof(float);
    appendBytes(bin, normals.data(), normSize);
    padTo4(bin, 0);

    size_t uvOffset = bin.size();
    size_t uvSize = uvs.size() * sizeof(float);
    appendBytes(bin, uvs.data(), uvSize);
    padTo4(bin, 0);

    size_t idxOffset = bin.size();
    size_t idxSize = indices.size() * sizeof(uint32_t);
    appendBytes(bin, indices.data(), idxSize);
    padTo4(bin, 0);

    bool hasTexture = (pngData != nullptr && pngSize > 0);
    size_t texOffset = bin.size();
    size_t texSize = hasTexture ? pngSize : 0;
    if (hasTexture) {
        appendBytes(bin, pngData, pngSize);
        padTo4(bin, 0);
    }

    std::ostringstream json;
    json << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Asteria3DStudio_Native_v0.3\"},"
         << "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
         << "\"nodes\":[{\"mesh\":0,\"name\":\"AsteriaMesh\"}],"
         << "\"materials\":[{\"name\":\"AsteriaMat\",\"pbrMetallicRoughness\":{"
         << (hasTexture ? "\"baseColorTexture\":{\"index\":0}," : "\"baseColorFactor\":[0.8,0.8,0.8,1.0],")
         << "\"metallicFactor\":0.0,\"roughnessFactor\":0.85}}],";

    if (hasTexture) {
        json << "\"textures\":[{\"source\":0}],"
             << "\"images\":[{\"bufferView\":4,\"mimeType\":\"image/png\"}],";
    }

    json << "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1,\"TEXCOORD_0\":2},"
         << "\"indices\":3,\"material\":0}]}],"
         << "\"buffers\":[{\"byteLength\":" << bin.size() << "}],"
         << "\"bufferViews\":["
         << "{\"buffer\":0,\"byteOffset\":" << posOffset << ",\"byteLength\":" << posSize << ",\"target\":34962},"
         << "{\"buffer\":0,\"byteOffset\":" << normOffset << ",\"byteLength\":" << normSize << ",\"target\":34962},"
         << "{\"buffer\":0,\"byteOffset\":" << uvOffset << ",\"byteLength\":" << uvSize << ",\"target\":34962},"
         << "{\"buffer\":0,\"byteOffset\":" << idxOffset << ",\"byteLength\":" << idxSize << ",\"target\":34963}";
    if (hasTexture) {
        json << ",{\"buffer\":0,\"byteOffset\":" << texOffset << ",\"byteLength\":" << texSize << "}";
    }
    json << "],\"accessors\":["
         << "{\"bufferView\":0,\"componentType\":5126,\"count\":" << vertCount << ",\"type\":\"VEC3\","
         << "\"min\":[" << minX << "," << minY << "," << minZ << "],"
         << "\"max\":[" << maxX << "," << maxY << "," << maxZ << "]},"
         << "{\"bufferView\":1,\"componentType\":5126,\"count\":" << vertCount << ",\"type\":\"VEC3\"},"
         << "{\"bufferView\":2,\"componentType\":5126,\"count\":" << vertCount << ",\"type\":\"VEC2\"},"
         << "{\"bufferView\":3,\"componentType\":5125,\"count\":" << indices.size() << ",\"type\":\"SCALAR\"}"
         << "]}";

    std::string jsonStr = json.str();
    std::vector<uint8_t> jsonChunk(jsonStr.begin(), jsonStr.end());
    padTo4(jsonChunk, 0x20); // space padding for JSON chunk

    uint32_t totalLength = 12 + 8 + static_cast<uint32_t>(jsonChunk.size()) + 8 + static_cast<uint32_t>(bin.size());

    std::ofstream out(outputPath, std::ios::binary);
    if (!out.is_open()) return false;

    uint32_t magic = 0x46546C67; // "glTF"
    uint32_t version = 2;
    out.write(reinterpret_cast<const char*>(&magic), 4);
    out.write(reinterpret_cast<const char*>(&version), 4);
    out.write(reinterpret_cast<const char*>(&totalLength), 4);

    uint32_t jsonLen = static_cast<uint32_t>(jsonChunk.size());
    uint32_t jsonType = 0x4E4F534A; // "JSON"
    out.write(reinterpret_cast<const char*>(&jsonLen), 4);
    out.write(reinterpret_cast<const char*>(&jsonType), 4);
    out.write(reinterpret_cast<const char*>(jsonChunk.data()), jsonChunk.size());

    uint32_t binLen = static_cast<uint32_t>(bin.size());
    uint32_t binType = 0x004E4942; // "BIN\0"
    out.write(reinterpret_cast<const char*>(&binLen), 4);
    out.write(reinterpret_cast<const char*>(&binType), 4);
    out.write(reinterpret_cast<const char*>(bin.data()), bin.size());

    out.close();
    return true;
}

} // namespace asteria

#endif
