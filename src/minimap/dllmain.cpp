#include "data.hpp"
#include "goblins.hpp"
#include "render.hpp"
#include "resources.hpp"

#include "api.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>

EROverlayAPI *api;

int init(EROverlayAPI *erOverlayAPI) {
    api = erOverlayAPI;

    auto core = GetModuleHandleW(L"EROverlay.dll");
    if (!core)
        core = GetModuleHandleW(L"winhttp.dll");
    auto getNative = core ? reinterpret_cast<const EROverlayNativeAPI *(*)(uint32_t)>(GetProcAddress(core, "getEROverlayNativeAPI")) : nullptr;
    er::minimap::nativeApi = getNative ? getNative(1) : nullptr;
    if (er::minimap::nativeApi && (er::minimap::nativeApi->size < ER_NATIVE_API_V1_SIZE || er::minimap::nativeApi->version != 1))
        er::minimap::nativeApi = nullptr;

    return 0;
}

void update() {
    static uint64_t lastSlowLog = 0;
    const uint64_t resourcesStarted = GetTickCount64();
    er::minimap::gResources.update();
    const uint64_t resourcesElapsed = GetTickCount64() - resourcesStarted;

    const uint64_t dataStarted = GetTickCount64();
    er::minimap::gData.update();
    const uint64_t dataElapsed = GetTickCount64() - dataStarted;

    const uint64_t now = GetTickCount64();
    if ((resourcesElapsed >= 100 || dataElapsed >= 100) && now >= lastSlowLog + 5000 &&
        er::minimap::nativeApi && er::minimap::nativeApi->log) {
        char message[160]{};
        std::snprintf(message, sizeof(message),
                      "[Minimap] slow update: resources=%llu ms data=%llu ms",
                      static_cast<unsigned long long>(resourcesElapsed),
                      static_cast<unsigned long long>(dataElapsed));
        er::minimap::nativeApi->log(message);
        lastSlowLog = now;
    }
}

static er::minimap::Renderer *renderer = nullptr;

int createRenderer(void *context, void *allocFunc, void *freeFunc, void *userData) {
    renderer = new er::minimap::Renderer();
    renderer->init(context, allocFunc, freeFunc, userData);
    return 0;
}

void destroyRenderer() {
    delete renderer;
    renderer = nullptr;
}

bool render() {
    if (!renderer)
        return false;
    return renderer->render();
}

void uninit() {
    destroyRenderer();
    er::minimap::gResources.stop();
    er::minimap::gGoblins.stop();
    er::minimap::nativeApi = nullptr;
}

static PluginExports exports = {init, uninit, update, createRenderer, destroyRenderer, render};

PLUGIN_DEFINE(exports)

// Immutable definitions, atomic CPU jobs and snapshots allow update/render
// concurrency; create/destroy/uninit remain excluded by the core lifecycle lock.
PLUGIN_EXPORT bool supportsConcurrentUpdateRender() { return true; }

PLUGIN_EXPORT ERRenderLayer getRenderLayer() { return ER_RENDER_LAYER_BELOW_UI; }
