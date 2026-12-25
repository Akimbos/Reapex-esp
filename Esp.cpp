// esp.cpp — Reapex ESP + Aimbot (JNI for Android)
// Build: arm64-v8a, C++17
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
static const uintptr_t OFF_GWORLD        = 0xa545268;
static const uintptr_t OFF_GUOBJECTARRAY = 0xa3e5910;
static const uintptr_t OFF_GNAMES        = 0xa3c9a38;

static const uintptr_t OFF_GI_LOCALPLAYERS = 0x38;
static const uintptr_t OFF_LP_PLAYERCTRL   = 0x30;
static const uintptr_t OFF_WORLD_GI        = 0x3b0;

static const uintptr_t OFF_PC_CONTROLROT   = 0x2d8;
static const uintptr_t OFF_PC_ACKPAWN      = 0x340;
static const uintptr_t OFF_PC_PLAYER       = 0x338;
static const uintptr_t OFF_PC_CAMERA       = 0x358;

static const uintptr_t OFF_ACTOR_ROOTCOMP  = 0x180;
static const uintptr_t OFF_SCENE_RELLOC    = 0x178;

struct FVector { float x, y, z; };
struct FRotator { float pitch, yaw, roll; };

static uintptr_t g_ue4_base = 0;

static int phdr_cb(struct dl_phdr_info* info, size_t, void* data) {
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

// Chain: GWorld -> GameInstance -> LocalPlayers[0] -> PlayerController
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

// Simple aim: writes yaw/pitch to ControlRotation
extern "C" JNIEXPORT void JNICALL
Java_com_bizzra_dumper_EspBridge_setControlRotation(JNIEnv*, jclass, jfloat pitch, jfloat yaw, jfloat roll) {
    uintptr_t pc = get_player_controller();
    if (!pc) return;
    FRotator r{pitch, yaw, roll};
    wr<FRotator>(pc + OFF_PC_CONTROLROT, r);
}
