#include "io/obj_loader.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

namespace engine {

    namespace {

        struct CornerRef {
            int position = -1;
            int normal = -1;
        };

        int resolveIndex(int raw, int count) {  // это шоб -1 -2 в нормальные если чо переводить, а еще -1 делат
            if (raw > 0) {
                return raw - 1;
            }
            if (raw < 0) {
                return count + raw;
            }
            return -1;
        }

        int toInt(const std::string& s) {
            if (s.empty()) {
                return 0;
            }
            return std::stoi(s);
        }

        CornerRef parseCorner(const std::string& token, int positionCount, int normalCount) {
            std::string parts[3];  // максимум 3 части: позиция - позиция/текстура - позиция//нормаль - позиция/текстура/нормаль
            int partCount = 0;

            for (char ch : token) {
                if (ch == '/') {
                    partCount++;
                    if (partCount > 2) {
                        break;
                    }
                }
                else {
                    parts[partCount].push_back(ch);
                }
            }

            CornerRef ref;
            ref.position = resolveIndex(toInt(parts[0]), positionCount);

            if (partCount >= 2) {
                ref.normal = resolveIndex(toInt(parts[2]), normalCount);
            }
            return ref;
        }

    } // namespace

    bool loadObj(const std::string& path, Mesh& outMesh) {
        std::ifstream in(path);

        std::vector<Vec3> positions;
        std::vector<Vec3> normals;

        std::map<std::pair<int, int>, std::uint32_t> vertexCache;

        std::string line;

        while (std::getline(in, line)) {
            const std::size_t comment = line.find('#');
            if (comment != std::string::npos) {
                line.erase(comment);
            }

            std::istringstream stream(line);
            std::string keyword;
            if (!(stream >> keyword)) {
                continue;   // пустая строка
            }

            if (keyword == "v") {
                Vec3 p;
                stream >> p.x >> p.y >> p.z;
                positions.push_back(p);
            }
            else if (keyword == "vn") {
                Vec3 n;
                stream >> n.x >> n.y >> n.z;
                normals.push_back(n);
            }
            else if (keyword == "f") {
                std::vector<std::uint32_t> corners;

                std::string token;
                while (stream >> token) {
                    const CornerRef ref = parseCorner(
                        token,
                        static_cast<int>(positions.size()),
                        static_cast<int>(normals.size()));

                    const std::pair<int, int> key{ ref.position, ref.normal };
                    auto it = vertexCache.find(key);

                    std::uint32_t vertexIndex = 0;
                    if (it == vertexCache.end()) {
                        MeshVertex vertex;
                        vertex.position = positions[ref.position];

                        if (ref.normal >= 0 && ref.normal < static_cast<int>(normals.size())) {
                            vertex.normal = normals[ref.normal];
                        }

                        vertexIndex = static_cast<std::uint32_t>(outMesh.vertices.size());
                        outMesh.vertices.push_back(vertex);
                        vertexCache.emplace(key, vertexIndex);
                    }
                    else {
                        vertexIndex = it->second;
                    }

                    corners.push_back(vertexIndex);
                }

                for (std::size_t i = 1; i + 1 < corners.size(); i++) {
                    outMesh.indices.push_back(corners[0]);
                    outMesh.indices.push_back(corners[i]);
                    outMesh.indices.push_back(corners[i + 1]);
                }
            }
        }

        return true;
    }

    void printMeshInfo(const Mesh& mesh) {
        std::printf("Mesh: %zu vertices, %zu triangles\n",
            mesh.vertices.size(),
            mesh.triangleCount());
    }

    bool meshHasNormals(const Mesh& mesh) {
        for (const MeshVertex& vertex : mesh.vertices) {
            if (lengthSquared(vertex.normal) > 0.0f) {
                return true;
            }
        }
        return false;
    }

    void computeVertexNormals(Mesh& mesh) {
        for (MeshVertex& vertex : mesh.vertices) {
            vertex.normal = Vec3{};
        }

        for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            MeshVertex& a = mesh.vertices[mesh.indices[i + 0]];
            MeshVertex& b = mesh.vertices[mesh.indices[i + 1]];
            MeshVertex& c = mesh.vertices[mesh.indices[i + 2]];

            const Vec3 faceNormal = cross(b.position - a.position, c.position - a.position);

            a.normal += faceNormal;
            b.normal += faceNormal;
            c.normal += faceNormal;
        }

        for (MeshVertex& vertex : mesh.vertices) {
            vertex.normal = normalized(vertex.normal);
        }
    }

} // namespace engine