#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

#include "nativeapi.h"

namespace er::minimap {
enum class DecorationSource : uint8_t { Grace, Landmark, Other };
struct Camera {
    float yawCos = 1;
    int32_t dummy0 = 0;
    float yawSin = 0;
    int32_t dummy1 = 0;
};
struct DecorationInfo {
    uint64_t id = 0;
    uint32_t iconId = 0;
    uint32_t maps = 0;
    float x = 0, y = 0;
    float rotationRad = 0;
    DecorationSource source = DecorationSource::Landmark;
    bool areaIcon = false;
    bool cleared = false;
    bool runtimeIcon = false;
};
struct PlayerMarkerInfo {
    int32_t id = -1;
    float x = 0, y = 0;
    uint8_t number = 0;
    uint8_t map = 0;
};
struct MemoMarkerInfo {
    int32_t id = -1;
    float x = 0, y = 0;
    uint8_t icon = 0;
    uint8_t map = 0;
};
struct CoopPlayerInfo {
    float x = 0, y = 0;
    float facingX = 0, facingY = 0;
    bool hostile = false;
};
template<typename T, size_t Capacity>
class MapMarkers {
public:
    [[nodiscard]] size_t size() const { return count_; }
    [[nodiscard]] bool empty() const { return !count_; }
    [[nodiscard]] const T *begin() const { return values_.data(); }
    [[nodiscard]] const T *end() const { return values_.data() + count_; }
    [[nodiscard]] const T &operator[](size_t index) const { return values_[index]; }
    void clear() { count_ = 0; }
    void push_back(const T &marker) {
        if (count_ < values_.size())
            values_[count_++] = marker;
    }

private:
    static_assert(Capacity <= UINT8_MAX);
    std::array<T, Capacity> values_{};
    uint8_t count_ = 0;
};
using PlayerMarkers = MapMarkers<PlayerMarkerInfo, 5>;
using MemoMarkers = MapMarkers<MemoMarkerInfo, 100>;
using CoopMarkers = MapMarkers<CoopPlayerInfo, ER_COOP_PLAYER_CAPACITY>;
struct MapSnapshot {
    ERMapState state{};
    Camera camera;
    bool valid = false;
    bool roundtable = false;
    uint32_t homeIcon = 48;
    std::span<const DecorationInfo> decorations;
    PlayerMarkers playerMarkers;
    MemoMarkers memoMarkers;
    CoopMarkers coopPlayers;

private:
    friend class Data;
    // Snapshot copies share immutable decoration storage; no per-frame vector
    // allocation/copy is needed on either the update or render thread.
    std::shared_ptr<const std::vector<DecorationInfo>> decorationStorage_;
};

// A legacy-map conversion found in a native tree, keyed by tree head and raw map.
struct MapConversion {
    bool found = false;
    uint32_t target = 0;
    float offset[3]{};
};
using MapConversionCache = std::map<std::pair<uintptr_t, uint32_t>, MapConversion>;

class Data {
public:
    void setShowOthers(bool show) { showOthers_.store(show, std::memory_order_relaxed); }
    void setShowCoopPlayers(bool show) { showCoopPlayers_.store(show, std::memory_order_relaxed); }
    void update();
    [[nodiscard]] MapSnapshot snapshot() const;

private:
    mutable std::mutex mutex_;
    MapSnapshot snapshot_;
    uint64_t markerRefresh_ = 0;
    std::atomic_bool showOthers_{false};
    std::atomic_bool showCoopPlayers_{true};
    bool collectedOthers_ = false;
    // Update-thread only: conversion trees are static within a game context.
    MapConversionCache conversions_;
    uint64_t conversionGeneration_ = 0;
    // Remote-player memory reads are sampled at 20 Hz; mapped positions are absolute map coordinates.
    CoopMarkers coopCache_;
    uint64_t coopNextSample_ = 0;
    uint64_t coopGeneration_ = 0;
    uintptr_t coopView_ = 0;
    uint32_t coopRawMapId_ = 0;
    int32_t coopMapId_ = -1;
    int32_t coopUnderground_ = -1;
    bool coopContextKnown_ = false;
    bool coopCacheValid_ = false;
    std::array<uint64_t, 7> diagnosticCounts_{}; // Update-thread only; log changed marker/resource counts.
};
extern Data gData;
[[nodiscard]] bool hiddenByGame();
} // namespace er::minimap
