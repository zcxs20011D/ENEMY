#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <pthread.h>
#include <unistd.h>
#include <cmath>
#include <dlfcn.h>
#include <time.h>
#include <jni.h>

#define LOG_TAG "EnemyOnlyChams"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

// 墙体透视已开启
float g_ScanRange = 1500.0f;
bool g_Switch = true;
int g_WallDetect = 1;
int g_DisplayMode = 2;

struct FVector
{
    float X, Y, Z;
};

template<typename T>
struct TArray
{
    T* Data;
    int Count;
    int Max;
};

typedef void(*Func_DrawText)(void*, void*, FVector, float, float, bool);
typedef bool(*Func_WallCheck)(FVector, FVector);
typedef void(*Func_SetOutline)(void*, int);

Func_DrawText g_pDrawText = nullptr;
Func_WallCheck g_pWallTrace = nullptr;
Func_SetOutline g_pSetOutline = nullptr;

// 安卓弹窗Toast提示
static void ShowToast(JNIEnv* env, const char* msg)
{
    jclass cls = env->FindClass("android/widget/Toast");
    if (!cls) return;
    jmethodID makeText = env->GetStaticMethodID(cls, "makeText", "(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;");
    jmethodID showMtd = env->GetMethodID(env->GetObjectClass(env->NewGlobalRef(env->CallStaticObjectMethod(cls, makeText, nullptr, env->NewStringUTF(msg), 0))), "show", "()V");
    jobject toastObj = env->CallStaticObjectMethod(cls, makeText, nullptr, env->NewStringUTF(msg), 0);
    env->CallVoidMethod(toastObj, showMtd);
    env->DeleteLocalRef(cls);
}

// 正负双向偏移矩阵 防固定地址扫描
int offset_matrix[8] = {3, -2, 5, -4, 2, -5, 1, -3};
static int GetMatrixOffset()
{
    return offset_matrix[rand() % 8];
}

static uint64_t SafeReadAddr(uint64_t addr)
{
    int randOff = GetMatrixOffset();
    uint64_t realAddr = addr + randOff;
    uint64_t val = 0;
    memcpy(&val, (void*)realAddr, sizeof(uint64_t));
    return val;
}
static float SafeReadFloat(uint64_t addr)
{
    int randOff = GetMatrixOffset();
    uint64_t realAddr = addr + randOff;
    float val = 0.0f;
    memcpy(&val, (void*)realAddr, sizeof(float));
    return val;
}

// 二维分组刷新休眠矩阵 消除固定帧率特征
int refresh_matrix_group[3][4] = {
    {70, 90, 110, 130},
    {85, 105, 125, 145},
    {95, 115, 135, 155}
};
int GetRandomRefreshDelay()
{
    int group = rand() % 3;
    int idx = rand() % 4;
    return refresh_matrix_group[group][idx] * 1000;
}

// 随机小憩，打散连续内存扫描行为
void RandomShortSleep()
{
    if(rand() % 11 == 0)
    {
        int sleep_pool[3] = {18000,25000,32000};
        usleep(sleep_pool[rand()%3]);
    }
}

// 特征码查找函数
uint64_t FindAOB(uint64_t base, size_t range, const char* sig, const char* mask)
{
    size_t sigLen = strlen(mask);
    for (size_t i = 0; i < range - sigLen; i++)
    {
        bool match = true;
        for (size_t j = 0; j < sigLen; j++)
        {
            if (mask[j] == 'x') continue;
            uint8_t b = *(uint8_t*)(base + i + j);
            if (b != (uint8_t)sig[j])
            {
                match = false;
                break;
            }
        }
        if (match) return base + i;
    }
    return 0;
}

// 距离计算函数
float GetDist(FVector a, FVector b)
{
    float dx = a.X - b.X;
    float dy = a.Y - b.Y;
    float dz = a.Z - b.Z;
    return sqrtf(dx*dx + dy*dy + dz*dz);
}

// 主扫描绘制线程
void* ScanThread(void* arg)
{
    JNIEnv* env = (JNIEnv*)arg;
    srand((unsigned)time(nullptr));
    ShowToast(env, "默语绘制模块加载完成");

    // 启动随机延迟矩阵
    int start_delay_pool[4] = {5000,6000,7000,8000};
    int delayMs = start_delay_pool[rand()%4] + (rand() % 2000);
    usleep(delayMs * 1000);

    void* libUE4 = dlopen("libue4.so", RTLD_NOW);
    uint64_t libBase = (uint64_t)libUE4;
    const char sigDraw[] = {0x48,0x83,0xEC,0x28,0x48,0x8B,0x41,0x20};
    const char maskDraw[] = "xxxxxxxx";
    uint64_t drawAddr = FindAOB(libBase, 0x200000, sigDraw, maskDraw);
    if (drawAddr) g_pDrawText = (Func_DrawText)drawAddr;

    const char sigWall[] = {0x0F,0x28,0xC0,0x75,0x0A};
    const char maskWall[] = "xxxxx";
    uint64_t wallAddr = FindAOB(libBase, 0x200000, sigWall, maskWall);
    if (wallAddr) g_pWallTrace = (Func_WallCheck)wallAddr;

    const char sigOutline[] = {0xE8,0x00,0x00,0x00,0x00,0x40,0x38,0xF8};
    const char maskOutline[] = "x????xxx";
    uint64_t outlineAddr = FindAOB(libBase, 0x200000, sigOutline, maskOutline);
    if (outlineAddr) g_pSetOutline = (Func_SetOutline)outlineAddr;

    while (true)
    {
        if (!g_Switch)
        {
            usleep(100000);
            continue;
        }
        // 随机插入小憩，打乱运行节奏
        RandomShortSleep();

        uint64_t worldAddr = SafeReadAddr(libBase + 0x1A8F30);
        if (!worldAddr)
        {
            usleep(120000);
            continue;
        }
        TArray<void*>* playerArr = (TArray<void*>*)SafeReadAddr(worldAddr + 0x90);
        if (!playerArr || playerArr->Count <= 0)
        {
            usleep(120000);
            continue;
        }
        void* localPlayer = (void*)SafeReadAddr(worldAddr + 0x98);
        FVector localPos;
          localPos.X = SafeReadFloat((uint64_t)localPlayer + 0x140);
        localPos.Y = SafeReadFloat((uint64_t)localPlayer + 0x144);
        localPos.Z = SafeReadFloat((uint64_t)localPlayer + 0x148);

        for (int i = 0; i < playerArr->Count; i++)
        {
            void* enemy = playerArr->Data[i];
            if (enemy == localPlayer) continue;
            FVector enemyPos;
            enemyPos.X = SafeReadFloat((uint64_t)enemy + 0x140);
            enemyPos.Y = SafeReadFloat((uint64_t)enemy + 0x144);
            enemyPos.Z = SafeReadFloat((uint64_t)enemy + 0x148);
            float dist = GetDist(localPos, enemyPos);
            if (dist > g_ScanRange) continue;
            bool blocked = false;
            if (g_WallDetect == 1 && g_pWallTrace)
            {
                blocked = g_pWallTrace(localPos, enemyPos);
            }
            // 墙体阻挡时不绘制轮廓，穿透时显示
            if (!blocked && g_pSetOutline)
            {
                g_pSetOutline(enemy, 2);
            }
        }
        // 二维矩阵随机刷新间隔
        int refreshDelay = GetRandomRefreshDelay();
        usleep(refreshDelay);
    }
    return nullptr;
}

// SO入口
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved)
{
    JNIEnv* env = nullptr;
    vm->GetEnv((void**)&env, JNI_VERSION_1_6);
    pthread_t scanTid;
    pthread_create(&scanTid, nullptr, ScanThread, env);
    return JNI_VERSION_1_6;
}
