#pragma once
#ifndef VK_USE_PLATFORM_ANDROID_KHR
#define VK_USE_PLATFORM_ANDROID_KHR
#endif
#include <android/asset_manager.h>
#include <android/native_window.h>
#include <vulkan/vulkan.h>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace amazing {

constexpr int kNumEffects = 17;
constexpr int kOutputFlat = 0;
constexpr int kOutputVR = 1;
constexpr int kOutputEquirect = 2;
constexpr int kOutputFulldome = 3;

class VulkanRenderer {
public:
    VulkanRenderer();
    ~VulkanRenderer();

    bool init(ANativeWindow* window, AAssetManager* assets, int width, int height);
    void shutdown();
    void resize(int width, int height);
    void setPaused(bool paused);

    void setEffect(int index);
    void setOutputMode(int mode);
    void setPalette(int index);
    void setParams(const float* p, int n);
    void setSensors(const float* rot, const float* gyro, const float* accel, const float* linear);
    void setAudio(const float* audio, int n);
    void setDisplayMetrics(float xdpi, float ydpi);
    void setPointer(float x, float y, float dx, float dy, int action);
    void resetView();
    void resetCamera();
    void setMenuState(bool visible, bool recenter);
    void setMenuTexture(int width, int height, const uint8_t* rgba, int stride);
    void getMenuHit(float* out);
    bool pickMenu(float sx, float sy, float* out);
    void getStats(float* out);
    std::string rendererInfo();

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace amazing
