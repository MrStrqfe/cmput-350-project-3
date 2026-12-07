#pragma once

#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "MathUtil.h"

// Finds values near a point without checking every value. Points go into square
// cells of cellSize; a query only looks at the cells its circle touches. With
// cellSize = query radius, that is 9 cells or fewer, so a search costs about
// the number of nearby values instead of the number of values (O(n) vs O(n^2) for all)
template <typename T>
class SpatialHash {
public:
    explicit SpatialHash(float cellSize) : mCellSize(cellSize) {}

    // Empties every cell, but keeps their memory for the next frame
    void Clear() {
        for (auto& [key, cell] : mCells) {
            cell.clear();
        }
    }

    void Insert(ECSEngine::Point2D p, const T& value) {
        mCells[Key(Cell(p.x), Cell(p.y))].emplace_back(p, value);
    }

    // Appends to out every value whose point is within radius of center (exact distance)
    void Query(ECSEngine::Point2D center, float radius, std::vector<T>& out) const {
        const float radiusSquared = radius * radius;
        for (int cx = Cell(center.x - radius); cx <= Cell(center.x + radius); ++cx) {
            for (int cy = Cell(center.y - radius); cy <= Cell(center.y + radius); ++cy) {
                const auto it = mCells.find(Key(cx, cy));
                if (it == mCells.end()) {
                    continue;
                }
                for (const auto& [p, value] : it->second) {
                    const float dx = p.x - center.x;
                    const float dy = p.y - center.y;
                    if (dx * dx + dy * dy <= radiusSquared) {
                        out.push_back(value);
                    }
                }
            }
        }
    }

private:
    // floor, not a cast: a cast rounds -0.5 up to cell 0, the same cell as +0.5
    int Cell(float coord) const {
        return static_cast<int>(std::floor(coord / mCellSize));
    }

    // Both cell numbers packed into one key: x in the high 32 bits, y in the low
    static std::uint64_t Key(int cx, int cy) {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(cx)) << 32) |
               static_cast<std::uint32_t>(cy);
    }

    float mCellSize;
    std::unordered_map<std::uint64_t, std::vector<std::pair<ECSEngine::Point2D, T>>> mCells;
};