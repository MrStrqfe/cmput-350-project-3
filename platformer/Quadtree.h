#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "MathUtil.h"

// Point quadtree for neighbour searches. A node holds up to kCapacity points, then
// splits into four quarters. A query skips any node whose box misses the search
// circle, so each moth only checks moths near it instead of all n
template <typename T>
class Quadtree {
public:
    // Empties the tree and sets the area it covers
    void Clear(const ECSEngine::Rect& bounds) {
        mNodes.clear();
        mNodes.push_back(Node(bounds, 0));
    }

    void Insert(ECSEngine::Point2D p, const T& value) {
        int n = 0;
        while (mNodes[n].firstChild != -1) {
            n = ChildFor(n, p);
        }
        mNodes[n].points.emplace_back(p, value);
        if (mNodes[n].points.size() > kCapacity && mNodes[n].depth < kMaxDepth) {
            Split(n);
        }
    }

    // Appends to out every value whose point is within radius of center (exact distance)
    void Query(ECSEngine::Point2D center, float radius, std::vector<T>& out) const {
        if (!mNodes.empty()) {
            Query(0, center, radius * radius, out);
        }
    }

private:
    static constexpr std::size_t kCapacity = 8;
    static constexpr int kMaxDepth = 8;  // stops endless splits when moths share a spot

    struct Node {
        Node(const ECSEngine::Rect& b, int d) : bounds(b), depth(d) {}
        ECSEngine::Rect bounds;
        int depth;
        int firstChild = -1;  // the 4 children are mNodes[firstChild..+3]; -1 = leaf
        std::vector<std::pair<ECSEngine::Point2D, T>> points;
    };

    // Children are ordered top-left, top-right, bottom-left, bottom-right
    int ChildFor(int n, ECSEngine::Point2D p) const {
        const ECSEngine::Rect& b = mNodes[n].bounds;
        const bool right = p.x >= b.topLeft.x + b.width / 2.0f;
        const bool below = p.y >= b.topLeft.y + b.height / 2.0f;
        return mNodes[n].firstChild + (below ? 2 : 0) + (right ? 1 : 0);
    }

    // Uses indices, not references: push_back can move mNodes
    void Split(int n) {
        const ECSEngine::Rect b = mNodes[n].bounds;
        const float w = b.width / 2.0f;
        const float h = b.height / 2.0f;
        const float x = b.topLeft.x;
        const float y = b.topLeft.y;
        const int depth = mNodes[n].depth + 1;
        const int first = static_cast<int>(mNodes.size());
        mNodes.push_back(Node(ECSEngine::Rect{ECSEngine::Point2D(x, y), w, h}, depth));
        mNodes.push_back(Node(ECSEngine::Rect{ECSEngine::Point2D(x + w, y), w, h}, depth));
        mNodes.push_back(Node(ECSEngine::Rect{ECSEngine::Point2D(x, y + h), w, h}, depth));
        mNodes.push_back(Node(ECSEngine::Rect{ECSEngine::Point2D(x + w, y + h), w, h}, depth));
        mNodes[n].firstChild = first;

        std::vector<std::pair<ECSEngine::Point2D, T>> points = std::move(mNodes[n].points);
        mNodes[n].points.clear();
        for (const auto& [p, value] : points) {
            mNodes[ChildFor(n, p)].points.emplace_back(p, value);
        }
        for (int c = first; c < first + 4; ++c) {
            if (mNodes[c].points.size() > kCapacity && depth < kMaxDepth) {
                Split(c);
            }
        }
    }

    void Query(int n, ECSEngine::Point2D center, float radiusSquared, std::vector<T>& out) const {
        const Node& node = mNodes[n];
        // Closest point of the box to the centre: too far means nothing inside can match
        const ECSEngine::Rect& b = node.bounds;
        const float cx = std::clamp(center.x, b.topLeft.x, b.topLeft.x + b.width);
        const float cy = std::clamp(center.y, b.topLeft.y, b.topLeft.y + b.height);
        if ((cx - center.x) * (cx - center.x) + (cy - center.y) * (cy - center.y) > radiusSquared) {
            return;
        }
        for (const auto& [p, value] : node.points) {
            const float dx = p.x - center.x;
            const float dy = p.y - center.y;
            if (dx * dx + dy * dy <= radiusSquared) {
                out.push_back(value);
            }
        }
        if (node.firstChild != -1) {
            for (int c = node.firstChild; c < node.firstChild + 4; ++c) {
                Query(c, center, radiusSquared, out);
            }
        }
    }

    std::vector<Node> mNodes;  // kept between frames to reuse memory
};
