// Esp.cpp — Reapex ESP + Aimbot (JNI)
#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>

#define LOG_TAG "ReapexESP"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

// ==== Reapex v1.3.672.559 offsets ====
static const uintptr_t OFF_GWORLD          = 0xa545268;
static const uintptr_t OFF_GUOBJECTARRAY   = 0xa3e5910;
static const uintptr_t OFF_GNAMES          = 0xa3c9a38;

static const uintptr_t OFF_WORLD_GI        = 0x3b0;
static const uintptr_t OFF_GI_LOCALPLAYERS = 0x38;
static const uintptr_t OFF_LP_PLAYERCTRL   = 0x30;

static const uintptr_t OFF_PC_CONTROLROT   = 0x2d8;
static const uintptr_t OFF_PC_ACKPAWN      = 0x340;
static const uintptr_t OFF_PC_PLAYER       = 0x338;
static const uintptr_t OFF_PC_CAMERA       = 0x358;

static const uintptr_t OFF_ACTOR_ROOTCOMP  = 0x180;
static const uintptr_t OFF_SCENE_RELLOC    = 0x178;

static const uintptr_t OFF_WORLD_LEVELS    = 0x378;
static const uintptr_t OFF_LEVEL_ACTORS    = 0x28;

struct FVector { float x, y, z; };
struct FRotator { float pitch, yaw, roll; };

static uintptr_t g_ue4_base = 0;

static int phdr_cb(struct dl_phdr_info* info, size_t, void*) {
    if (info->dlpi_name && strstr(info->dlpi_name, "libUE4.so")) {
        g_ue4_base = info->dlpi_addr;
        return 1;
    }
    return 0;
}
static uintptr_t ue4_base() {
    if (!g_ue4_base) dl_iterate_phdr(phdr_cb, nullptr);
    return g_ue4_base;
}

template<typename T> static T rd(uintptr_t addr) { return *(T*)addr; }
template<typename T> static void wr(uintptr_t addr, T val) { *(T*)addr = val; }

static uintptr_t get_player_controller() {
    uintptr_t base = ue4_base();
    if (!base) return 0;
    uintptr_t world = rd<uintptr_t>(base + OFF_GWORLD);
    if (!world) return 0;
    uintptr_t gi = rd<uintptr_t>(world + OFF_WORLD_GI);
    if (!gi) return 0;
    uintptr_t lp = rd<uintptr_t>(gi + OFF_GI_LOCALPLAYERS);
    if (!lp) return 0;
    return rd<uintptr_t>(lp + OFF_LP_PLAYERCTRL);
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_bizzra_dumper_EspBridge_getPlayerController(JNIEnv*, jclass) {
    return (jlong)get_player_controller();
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_bizzra_dumper_EspBridge_getControlRotation(JNIEnv* env, jclass) {
    uintptr_t pc = get_player_controller();
    jfloatArray out = env->NewFloatArray(3);
    if (!pc) return out;
    FRotator r = rd<FRotator>(pc + OFF_PC_CONTROLROT);
    float vals[3] = { r.pitch, r.yaw, r.roll };
    env->SetFloatArrayRegion(out, 0, 3, vals);
    return out;
}

extern "C" JNIEXPORT jlong JNICALL
Java_com_bizzra_dumper_EspBridge_getLocalPawn(JNIEnv*, jclass) {
    uintptr_t pc = get_player_controller();
    if (!pc) return 0;
    return (jlong)rd<uintptr_t>(pc + OFF_PC_ACKPAWN);
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_bizzra_dumper_EspBridge_getActorLocation(JNIEnv* env, jclass, jlong actor) {
    jfloatArray out = env->NewFloatArray(3);
    if (!actor) return out;
    uintptr_t rc = rd<uintptr_t>((uintptr_t)actor + OFF_ACTOR_ROOTCOMP);
    if (!rc) return out;
    FVector v = rd<FVector>(rc + OFF_SCENE_RELLOC);
    float vals[3] = { v.x, v.y, v.z };
    env->SetFloatArrayRegion(out, 0, 3, vals);
    return out;
}

extern "C" JNIEXPORT void JNICALL
Java_com_bizzra_dumper_EspBridge_setControlRotation(JNIEnv*, jclass, jfloat pitch, jfloat yaw, jfloat roll) {
    uintptr_t pc = get_player_controller();
    if (!pc) return;
    FRotator r{pitch, yaw, roll};
    wr<FRotator>(pc + OFF_PC_CONTROLROT, r);
}

// ==== Обход Levels -> Actors ====
extern "C" JNIEXPORT jlongArray JNICALL
Java_com_bizzra_dumper_EspBridge_getActors(JNIEnv* env, jclass) {
    std::vector<jlong> out;
    uintptr_t base = ue4_base();
    if (!base) return env->NewLongArray(0);
    uintptr_t world = rd<uintptr_t>(base + OFF_GWORLD);
    if (!world) return env->NewLongArray(0);

    // TArray<ULevel*> Levels at world + 0x378
    uintptr_t levels_data = rd<uintptr_t>(world + OFF_WORLD_LEVELS);
    int32_t levels_num = rd<int32_t>(world + OFF_WORLD_LEVELS + 8);
    if (!levels_data || levels_num <= 0 || levels_num > 100) return env->NewLongArray(0);

    for (int32_t i = 0; i < levels_num; i++) {
        uintptr_t level = rd<uintptr_t>(levels_data + i * 8);
        if (!level) continue;
        // TArray<Actor*> Actors at level + 0x28
        uintptr_t actors_data = rd<uintptr_t>(level + OFF_LEVEL_ACTORS);
        int32_t actors_num = rd<int32_t>(level + OFF_LEVEL_ACTORS + 8);
        if (!actors_data || actors_num <= 0 || actors_num > 5000) continue;
        for (int32_t j = 0; j < actors_num; j++) {
            uintptr_t actor = rd<uintptr_t>(actors_data + j * 8);
            if (actor) out.push_back((jlong)actor);
        }
    }

    jlongArray arr = env->NewLongArray((jsize)out.size());
    if (!out.empty()) env->SetLongArrayRegion(arr, 0, (jsize)out.size(), out.data());
    return arr;
}

// ==== Получить позицию по адресу актора ====
extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_bizzra_dumper_EspBridge_getPos(JNIEnv* env, jclass, jlong actor) {
    jfloatArray out = env->NewFloatArray(3);
    if (!actor) return out;
    uintptr_t rc = rd<uintptr_t>((uintptr_t)actor + OFF_ACTOR_ROOTCOMP);
    if (!rc) return out;
    FVector v = rd<FVector>(rc + OFF_SCENE_RELLOC);
    float vals[3] = { v.x, v.y, v.z };
    env->SetFloatArrayRegion(out, 0, 3, vals);
    return out;
}
// ==== Camera / W2S ====
struct FMinimalViewInfo {
    FVector Location;   // 0x00
    FRotator Rotation;  // 0x0c
    float FOV;          // 0x18
};

static bool world_to_screen(const FVector& world, float screenW, float screenH,
                            float& outX, float& outY) {
    uintptr_t base = ue4_base();
    if (!base) return false;
    uintptr_t pc = get_player_controller();
    if (!pc) return false;
    uintptr_t camMgr = rd<uintptr_t>(pc + OFF_PC_CAMERA);
    if (!camMgr) return false;

    uintptr_t pov = camMgr + 0x2f0 + 0x10;
    FMinimalViewInfo view = rd<FMinimalViewInfo>(pov);
    if (view.FOV <= 1.0f || view.FOV > 170.0f) return false;

    float dx = world.x - view.Location.x;
    float dy = world.y - view.Location.y;
    float dz = world.z - view.Location.z;

    float yaw = view.Rotation.yaw * 3.14159265f / 180.0f;
    float pitch = view.Rotation.pitch * 3.14159265f / 180.0f;

    float sy = sinf(yaw), cy = cosf(yaw);
    float sp = sinf(pitch), cp = cosf(pitch);

    float x1 = dx * cy - dy * sy;
    float y1 = dx * sy + dy * cy;
    float z1 = dz;

    float x2 = x1;
    float y2 = y1 * cp - z1 * sp;
    float z2 = y1 * sp + z1 * cp;

    if (z2 < 0.1f) return false;

    float f = (screenH * 0.5f) / tanf(view.FOV * 3.14159265f / 360.0f);
    outX = screenW * 0.5f + (x2 / z2) * f;
    outY = screenH * 0.5f - (y2 / z2) * f;
    return true;
}

extern "C" JNIEXPORT jfloatArray JNICALL
Java_com_bizzra_dumper_EspBridge_getScreenPos(JNIEnv* env, jclass, jlong actor, jint screenW, jint screenH) {
    jfloatArray out = env->NewFloatArray(3);
    if (!actor) return out;
    uintptr_t rc = rd<uintptr_t>((uintptr_t)actor + OFF_ACTOR_ROOTCOMP);
    if (!rc) return out;
    FVector loc = rd<FVector>(rc + OFF_SCENE_RELLOC);
    float x = 0, y = 0;
    bool vis = world_to_screen(loc, (float)screenW, (float)screenH, x, y);
    float vals[3] = { x, y, vis ? 1.0f : 0.0f };
    env->SetFloatArrayRegion(out, 0, 3, vals);
    return out;
}
