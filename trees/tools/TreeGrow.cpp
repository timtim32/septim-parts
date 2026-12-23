// tree_grow FILE SEED...    grows trees from a file and prints what came out
#include "septim/trees/Tree.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

using namespace septim::trees;

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::printf("tree_grow FILE SEED...    grows trees from a file and prints what came out\n");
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
    for (int i = 2; i < argc; ++i)
    {
        const auto start = std::chrono::steady_clock::now();
        std::string error;
        const std::optional<Tree> tree =
            GrowTree(*file, static_cast<std::uint32_t>(std::strtoul(argv[i], nullptr, 10)), {}, error);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        if (!tree)
        {
            std::printf("seed %s: %s\n", argv[i], error.c_str());
            return 1;
        }
        std::printf("seed %s: height %.1f, width %.1f by %.1f, trunk %.1f high and %.2f wide, %.1f ms\n", argv[i],
                    double{tree->height}, double{tree->widthX}, double{tree->widthY}, double{tree->trunkHeight},
                    double{tree->trunkWidth}, ms);
        for (const Mesh& m : tree->branchLevels)
            std::printf("  branches: %zu points, %zu triangles\n", m.points.size(), m.triangles.size() / 3);
        for (const LeafLevel& l : tree->leafLevels)
            std::printf("  leaves: %u, cards %.2f times as large\n", static_cast<unsigned>(l.count),
                        double{l.cardScale});
    }
    return 0;
}
