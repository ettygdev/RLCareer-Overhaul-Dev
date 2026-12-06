#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace root_menu {
struct Edit {
    std::size_t offset, removed;
    std::span<const unsigned char> replacement;
};
struct Patch {
    int originalSize, patchedSize;
    std::uint64_t originalHash, patchedHash;
    std::span<const Edit> edits;
};

#include "root-menu-deltas.inc"

inline std::uint64_t fingerprint(std::span<const unsigned char> bytes) {
    std::uint64_t hash = 14695981039346656037ull;
    for (auto byte : bytes) hash = (hash ^ byte)*1099511628211ull;
    return hash;
}
inline std::vector<unsigned char> apply(std::span<const unsigned char> original, const Patch& patch) {
    if (original.size() != static_cast<std::size_t>(patch.originalSize) ||
        fingerprint(original) != patch.originalHash) return {};
    std::vector<unsigned char> result;
    result.reserve(patch.patchedSize);
    std::size_t end = 0;
    for (const auto& edit : patch.edits) {
        if (edit.offset < end || edit.offset > original.size() ||
            edit.removed > original.size() - edit.offset) return {};
        result.insert(result.end(), original.begin() + end, original.begin() + edit.offset);
        result.insert(result.end(), edit.replacement.begin(), edit.replacement.end());
        end = edit.offset + edit.removed;
    }
    result.insert(result.end(), original.begin() + end, original.end());
    if (result.size() != static_cast<std::size_t>(patch.patchedSize) ||
        fingerprint(result) != patch.patchedHash) return {};
    return result;
}
}
