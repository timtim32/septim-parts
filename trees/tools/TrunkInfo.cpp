// trunk_info rings|points FILE SEED...    grows the trunk of a tree file and prints its rings or its points as a table
#include "septim/trees/Trunk.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

using namespace septim::trees;

namespace
{
void PrintRings(const Trunk& trunk)
{
    for (std::size_t i = 0; i < trunk.rings.size(); ++i)
    {
        const Ring& r = trunk.rings[i];
        std::printf("%u,%.9g,%.9g,%.9g,%zu,%.9g,%.9g,%.9g,%.9g\n", static_cast<unsigned>(trunk.seed), trunk.length,
                    trunk.width, trunk.height, i, r.centre.x, r.centre.y, r.centre.z, r.radius);
    }
}

void PrintPoints(const TreeFile& file, const Trunk& trunk)
{
    const Mesh mesh = MakeTrunkMesh(file, trunk);
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        const MeshPoint& p = mesh.points[i];
        std::printf("%u,%zu", static_cast<unsigned>(trunk.seed), i);
        for (const Vec3& v : {p.position, p.normal, p.tangent, p.secondTangent})
            std::printf(",%.9g,%.9g,%.9g", double{v.x}, double{v.y}, double{v.z});
        std::printf(",%.9g,%.9g,%.9g,%u\n", double{p.across}, double{p.along}, double{p.windWeight},
                    static_cast<unsigned>(mesh.windGroup));
    }
}
} // namespace

int main(int argc, char** argv)
{
    const bool points = argc > 1 && std::strcmp(argv[1], "points") == 0;
    if (argc < 4 || (!points && std::strcmp(argv[1], "rings") != 0))
    {
        std::printf("trunk_info rings|points FILE SEED...    prints the trunk of a tree file as a table\n");
        return 2;
    }
    std::ifstream in(argv[2], std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    ReadError readError;
    const std::optional<TreeFile> file = ReadTreeFile(bytes.data(), bytes.size(), readError);
    if (!file)
    {
        std::printf("byte %zu: %s\n", readError.offset, readError.message.c_str());
        return 1;
    }
    std::printf("%s\n", points ? "seed,point,x,y,z,normal x,normal y,normal z,tangent 1 x,tangent 1 y,tangent 1 z,"
                                 "tangent 2 x,tangent 2 y,tangent 2 z,across,along,wind weight,wind group"
                               : "seed,length,width,height,ring,x,y,z,radius");
    for (int i = 3; i < argc; ++i)
    {
        std::string error;
        const std::optional<Trunk> trunk =
            GrowTrunk(*file, static_cast<std::uint32_t>(std::strtoul(argv[i], nullptr, 10)), error);
        if (!trunk)
        {
            std::printf("seed %s: %s\n", argv[i], error.c_str());
            return 1;
        }
        if (points)
            PrintPoints(*file, *trunk);
        else
            PrintRings(*trunk);
    }
    return 0;
}
