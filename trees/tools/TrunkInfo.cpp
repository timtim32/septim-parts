// trunk_info FILE SEED...    grows the trunk of a tree file and prints its rings as a table
#include "septim/trees/Trunk.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

using namespace septim::trees;

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf("trunk_info FILE SEED...    grows the trunk of a tree file and prints its rings as a table\n");
        return 2;
    }
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    ReadError readError;
    const std::optional<TreeFile> file = ReadTreeFile(bytes.data(), bytes.size(), readError);
    if (!file)
    {
        std::printf("byte %zu: %s\n", readError.offset, readError.message.c_str());
        return 1;
    }
    std::printf("seed,length,width,ring,x,y,z,radius\n");
    for (int i = 2; i < argc; ++i)
    {
        const auto seed = static_cast<std::uint32_t>(std::strtoul(argv[i], nullptr, 10));
        std::string error;
        const std::optional<Trunk> trunk = GrowTrunk(*file, seed, error);
        if (!trunk)
        {
            std::printf("seed %u: %s\n", static_cast<unsigned>(seed), error.c_str());
            return 1;
        }
        for (std::size_t r = 0; r < trunk->rings.size(); ++r)
        {
            const TrunkRing& ring = trunk->rings[r];
            std::printf("%u,%.9g,%.9g,%zu,%.9g,%.9g,%.9g,%.9g\n", static_cast<unsigned>(seed), trunk->length,
                        trunk->width, r, ring.centre.x, ring.centre.y, ring.centre.z, ring.radius);
        }
    }
    return 0;
}
