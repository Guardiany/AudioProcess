//
// Created by kingc on 2026/1/26.
//

#ifndef AIAGENT_APM_H
#define AIAGENT_APM_H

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
#include "common_audio/vad/include/vad.h"
#include "common_audio/vad/include/webrtc_vad.h"

#include "api/audio/echo_canceller3_config.h"
#include "api/audio/echo_canceller3_factory.h"
#include "modules/audio_processing/high_pass_filter.h"
#include "modules/audio_processing/audio_buffer.h"

#define LOGV(...) __android_log_print(ANDROID_LOG_VERBOSE, TAG, __VA_ARGS__)

class ApmWrapper
{
public:
    ApmWrapper(bool aec3Enable, int8_t nsLevel);
    ~ApmWrapper() = default;
    int InitAec();
    void InitAec3();
    int ProcessReverseStreamAec3(short* data);
    int ProcessStreamAec3(short* data, int16_t* out);
    int ProcessStream(short* data, int16_t* out);
    int ProcessReverseStream(short* data);
    int ProcessAdaptiveGain(short* data);
    int SetAecLevel(int8_t level);

private:
    // WebRTC AECM实例（回声消除核心对象）
    void* aecmInst;
    rtc::scoped_refptr<webrtc::AudioProcessing> apm;
    std::unique_ptr<webrtc::EchoControl> aec3;
    std::unique_ptr<webrtc::HighPassFilter> hp_filter;
    std::unique_ptr<webrtc::AudioBuffer> remote_buffer;
    std::unique_ptr<webrtc::AudioBuffer> near_buffer;
    std::unique_ptr<webrtc::AudioBuffer> output_buffer;
    std::unique_ptr<webrtc::Vad> vad_; // VAD实例

    webrtc::Resampler resampler_;
    short temp_48k_buf_[FRAME_SIZE] = {0};

    webrtc::EchoCanceller3Config GetAec3Config16k();
};


#endif //AIAGENT_APM_H
