#include <jni.h>

#include <stdlib.h> // for NULL
#include <assert.h>
#include <stddef.h>
#include <unistd.h>
#include <memory>

#include <android/log.h>

#include "com_webrtc_audioprocessing_Aec3.h"
#include "modules/audio_processing/aecm/echo_control_mobile.h"
#include "modules/audio_processing/include/audio_processing.h"
#include "modules/audio_processing/agc2/adaptive_digital_gain_controller.h"
#include "modules/audio_processing/agc2/cpu_features.h"
#include "modules/audio_processing/agc2/rnn_vad/rnn.h"
#include "modules/audio_processing/agc2/rnn_vad/features_extraction.h"
#include "modules/audio_processing/agc2/rnn_vad/common.h"
#include "modules/audio_processing/include/audio_frame_view.h"
#include "modules/audio_processing/logging/apm_data_dumper.h"
#include "common_audio/resampler/include/push_resampler.h"
#include "common_audio/resampler/include/resampler.h"

#include "api/audio/echo_canceller3_config.h"
#include "api/audio/echo_canceller3_factory.h"
#include "modules/audio_processing/high_pass_filter.h"
#include "modules/audio_processing/audio_buffer.h"
#include "apm.h"

using namespace std;


// 日志宏定义
#define LOGV(...) __android_log_print(ANDROID_LOG_VERBOSE, TAG, __VA_ARGS__)
static void set_ctx(JNIEnv *env, jobject thiz, void *ctx)
{
    jclass cls = env->GetObjectClass(thiz);
    jfieldID fid = env->GetFieldID(cls, "objData", "J");
    env->SetLongField(thiz, fid, (jlong)ctx);
}

static void *get_ctx(JNIEnv *env, jobject thiz)
{
    jclass cls = env->GetObjectClass(thiz);
    jfieldID fid = env->GetFieldID(cls, "objData", "J");
    return (void *)env->GetLongField(thiz, fid);
}


#ifdef __cplusplus
extern "C"
{
#endif

    JNIEXPORT jboolean JNICALL Java_com_webrtc_audioprocessing_Apm_nativeCreateApmInstance(JNIEnv *env, jobject thiz, jboolean aec3Enable, jint nsLevel)
    {
        ApmWrapper *apm = new ApmWrapper(aec3Enable, nsLevel);

        if (apm == nullptr)
            return JNI_FALSE;
        else
        {
            set_ctx(env, thiz, apm);
            LOGV("created");
            return JNI_TRUE;
        }
    };

    JNIEXPORT void JNICALL Java_com_webrtc_audioprocessing_Apm_nativeFreeApmInstance(JNIEnv *env, jobject thiz)
    {
        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
        delete apm;
        LOGV("destroyed");
    };

    JNIEXPORT jint JNICALL Java_com_webrtc_audioprocessing_Apm_processStream(JNIEnv *env, jobject thiz, jshortArray nearEnd, jshortArray out_buffer)
    {
        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
        int16_t native_out_buffer[OUTPUT_FRAME_SIZE] = {0};
        short *buffer = (short *)env->GetShortArrayElements(nearEnd, nullptr);
        int ret = apm->ProcessStreamAec3(buffer, native_out_buffer);
        jshort* out_data_ptr = env->GetShortArrayElements(out_buffer, nullptr);
        for (int i = 0; i < OUTPUT_FRAME_SIZE; ++i) {
            out_data_ptr[i] = static_cast<jshort>(native_out_buffer[i]);
        }
        env->ReleaseShortArrayElements(out_buffer, out_data_ptr, 0);
        return ret;
    };

    JNIEXPORT jint JNICALL Java_com_webrtc_audioprocessing_Apm_processReverseStream(JNIEnv *env, jobject thiz, jshortArray audio_data, jint length)
    {
        if ( audio_data == nullptr || length <= 0) {
            // 参数无效：音频数据为空"
            return JNI_FALSE;
        }

        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
        short *buffer = (short *)env->GetShortArrayElements(audio_data, nullptr);

        int ret = apm->ProcessReverseStreamAec3(buffer);
        return ret;
    }

    JNIEXPORT jint JNICALL Java_com_webrtc_audioprocessing_Apm_set_1stream_1delay_1ms(JNIEnv *env, jobject thiz, jint delay)
    {
        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
//        return apm->_apm->set_stream_delay_ms(delay);
        return 0;
    }

    JNIEXPORT jint JNICALL Java_com_webrtc_audioprocessing_Apm_setAecLevel(JNIEnv *env, jobject thiz, jint level)
    {
        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
        return apm->SetAecLevel(level);
    }

    JNIEXPORT jint JNICALL Java_com_webrtc_audioprocessing_Apm_processAdaptiveGain(JNIEnv *env, jobject thiz, jshortArray nearEnd, jshortArray out_buffer)
    {
        ApmWrapper *apm = (ApmWrapper *)get_ctx(env, thiz);
        jsize array_len = env->GetArrayLength(nearEnd);
        short *buffer = (short *)env->GetShortArrayElements(nearEnd, nullptr);
        int ret = apm->ProcessAdaptiveGain(buffer);
        env->SetShortArrayRegion(
                out_buffer,
                0,
                array_len,
                buffer
        );
        env->ReleaseShortArrayElements(nearEnd, buffer, JNI_ABORT);
        return ret;
    }

#ifdef __cplusplus
}
#endif
