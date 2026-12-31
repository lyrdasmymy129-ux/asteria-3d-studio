#include <jni.h>
#include <string>
#include <vector>
#include <cmath>
#include <android/log.h>
#include "glb_writer.h"

#define LOG_TAG "AsteriaNative"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

extern "C"
JNIEXPORT jstring JNICALL
Java_com_asteria_studio_NativeBridge_getEngineVersion(JNIEnv* env, jobject /* thiz */) {
    return env->NewStringUTF("Asteria 3D Native Engine v0.3 (arm64-v8a GLB + Sharpness)");
}

extern "C"
JNIEXPORT jdouble JNICALL
Java_com_asteria_studio_NativeBridge_computeSharpness(
    JNIEnv* env,
    jobject /* thiz */,
    jbyteArray lumaBytes,
    jint width,
    jint height
) {
    if (!lumaBytes || width < 3 || height < 3) return 0.0;
    jsize len = env->GetArrayLength(lumaBytes);
    if (len < width * height) return 0.0;

    jbyte* data = env->GetByteArrayElements(lumaBytes, nullptr);
    double sum = 0.0;
    double sumSq = 0.0;
    int count = 0;

    for (int y = 1; y < height - 1; ++y) {
        for (int x = 1; x < width - 1; ++x) {
            auto px = [&](int ix, int iy) -> int {
                return static_cast<uint8_t>(data[iy * width + ix]);
            };
            int lap = 4 * px(x, y) - px(x - 1, y) - px(x + 1, y) - px(x, y - 1) - px(x, y + 1);
            sum += lap;
            sumSq += static_cast<double>(lap) * static_cast<double>(lap);
            ++count;
        }
    }

    env->ReleaseByteArrayElements(lumaBytes, data, JNI_ABORT);
    if (count == 0) return 0.0;
    double mean = sum / count;
    return (sumSq / count) - (mean * mean);
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_asteria_studio_NativeBridge_exportHeightfieldGlb(
    JNIEnv* env,
    jobject /* thiz */,
    jstring outputPath,
    jbyteArray rgbaBytes,
    jint width,
    jint height,
    jint gridCols,
    jint gridRows,
    jfloat depthScale,
    jbyteArray pngBytes
) {
    const char* pathChars = env->GetStringUTFChars(outputPath, nullptr);
    std::string outPath(pathChars);
    env->ReleaseStringUTFChars(outputPath, pathChars);

    jbyte* rgbaPtr = env->GetByteArrayElements(rgbaBytes, nullptr);
    jbyte* pngPtr = pngBytes ? env->GetByteArrayElements(pngBytes, nullptr) : nullptr;
    jsize pngLen = pngBytes ? env->GetArrayLength(pngBytes) : 0;

    bool ok = asteria::writeGlbFromRgbaHeightfield(
        outPath,
        reinterpret_cast<const uint8_t*>(rgbaPtr),
        width,
        height,
        gridCols,
        gridRows,
        depthScale,
        reinterpret_cast<const uint8_t*>(pngPtr),
        static_cast<size_t>(pngLen)
    );

    if (pngBytes && pngPtr) {
        env->ReleaseByteArrayElements(pngBytes, pngPtr, JNI_ABORT);
    }
    env->ReleaseByteArrayElements(rgbaBytes, rgbaPtr, JNI_ABORT);

    LOGI("exportHeightfieldGlb -> %s (%s)", outPath.c_str(), ok ? "OK" : "FAILED");
    return ok ? JNI_TRUE : JNI_FALSE;
}
