//
// Created by kingc on 2026/1/26.
//

#include "apm.h"

using namespace std;

// 构造函数：初始化AECM（aec3Enable控制是否启用回声消除，nsLevel是降噪等级）
ApmWrapper::ApmWrapper(bool aec3Enable, int8_t nsLevel):
        aecmInst(webrtc::WebRtcAecm_Create()),
        resampler_(SAMPLE_RATE, OUTPUT_SAMPLE_RATE, CHANNEL_NUM)
{
    InitAec();
//    InitAec3();
}

int ApmWrapper::InitAec() {
    webrtc::EchoCanceller3Config aec3_config;

    // ===== 延迟稳定 =====
    aec3_config.delay.use_external_delay_estimator = false; // 先保持内部估计，如不稳再改为 true
    aec3_config.delay.delay_estimate_smoothing = 0.95f;
    aec3_config.delay.delay_headroom_samples = 64;
    aec3_config.delay.hysteresis_limit_blocks = 3;

//    aec3_config.delay.num_filters = 8;

    // ===== 滤波器快速恢复 =====
    aec3_config.filter.refined.error_floor = 0.0008f;        // 更快收敛
    aec3_config.filter.coarse.rate = 0.85f;
    aec3_config.filter.coarse_reset_hangover_blocks = 10;
    aec3_config.filter.conservative_initial_phase = false;

    // ===== 双讲检测：降低阈值，缩短保持 =====
    aec3_config.suppressor.dominant_nearend_detection.enr_threshold = 0.5f;   // 关键
    aec3_config.suppressor.dominant_nearend_detection.hold_duration = 30;      // 较短
    aec3_config.suppressor.nearend_average_blocks = 2;                         // 快速切换
    aec3_config.suppressor.use_subband_nearend_detection = true;               // 启用子带
    aec3_config.suppressor.subband_nearend_detection.nearend_threshold = 0.6f;

    // ===== 抑制器增强（尤其是近端模式）=====
    aec3_config.suppressor.nearend_tuning.max_inc_factor = 2.8f;               // 提高
    aec3_config.suppressor.nearend_tuning.max_dec_factor_lf = 0.2f;            // 降低
    aec3_config.suppressor.normal_tuning.max_inc_factor = 2.8f;                // 保持一致

    // 高频抑制
    aec3_config.suppressor.high_bands_suppression.enr_threshold = 0.6f;
    aec3_config.suppressor.high_bands_suppression.max_gain_during_echo = 0.6f;

    // ===== 时钟漂移 =====
    aec3_config.echo_removal_control.has_clock_drift = true;
    aec3_config.filter.coarse.rate = 0.6f;      // 配合降低

    std::unique_ptr<webrtc::EchoControlFactory> echo_factory = std::make_unique<webrtc::EchoCanceller3Factory>(aec3_config);
    apm = webrtc::AudioProcessingBuilder()
                    .SetEchoControlFactory(std::move(echo_factory))   // 注入 AEC3
                    .Create();
    if (!apm) {
        // 处理创建失败
        return -1;
    }
    webrtc::AudioProcessing::Config config;
    // 启用高通滤波器
    config.high_pass_filter.enabled = true;
    // 启用噪声抑制
    config.noise_suppression.enabled = true;
    config.noise_suppression.level = webrtc::AudioProcessing::Config::NoiseSuppression::Level::kModerate;
    // 启用增益控制（AGC）
    config.gain_controller1.enabled = true;
    config.gain_controller1.mode =
            webrtc::AudioProcessing::Config::GainController1::kAdaptiveDigital;
    config.gain_controller1.target_level_dbfs = 3;
    config.gain_controller1.compression_gain_db = 9;
    config.gain_controller1.enable_limiter = true;
    apm->ApplyConfig(config);
//
    webrtc::ProcessingConfig processing_config = {{
        {SAMPLE_RATE, CHANNEL_NUM},
        {SAMPLE_RATE, CHANNEL_NUM},
        {SAMPLE_RATE, CHANNEL_NUM},
        {SAMPLE_RATE, CHANNEL_NUM}
        },};
    int ret = apm->Initialize(processing_config);
    apm->set_stream_delay_ms(DELAY_ESTIMATE);
    return ret;
}

void ApmWrapper::InitAec3()
{
    webrtc::EchoCanceller3Config config;

    // 核心固定延迟
    config.delay.fixed_capture_delay_samples = SAMPLE_RATE * DELAY_ESTIMATE * 0.001;
    // 提高平滑度，让动态估计几乎不偏离固定值
    config.delay.delay_estimate_smoothing = 0.85f;
    config.delay.delay_estimate_smoothing_delay_found = 0.85f;
    // 关闭外部延迟估计，避免干扰固定值
    config.delay.use_external_delay_estimator = false;

    // ************************
    // 保留32采样点（2ms）的容差，覆盖小幅漂移
//    config.delay.delay_headroom_samples = 32;
//    // 提高检测阈值，减少虚假延迟候选（避免误触发延迟变化）
//    config.delay.delay_candidate_detection_threshold = 0.3f;
//    // 收敛后阈值从20→25，提高延迟判定的置信度
//    config.delay.delay_selection_thresholds = {5, 25};
//    // 关闭预回声检测，避免干扰固定延迟（预回声易误判）
//    config.delay.detect_pre_echo = false;
    // ***************************

    // 优化滤波器更新速度
    // 加快收敛后更新
    config.filter.refined.leakage_converged = 0.00003f;
    // 弱信号也能触发更新
    config.filter.refined.noise_gate = 10000000.f;

    // ****************
    config.filter.conservative_initial_phase = false; // 关闭保守初始阶段，加快收敛
    // 精细滤波器（收敛后）：降低噪声门限+减慢泄漏，让滤波器更“粘”回声路径
    config.filter.refined = {
            13, // length_blocks保留13（16k下≈0.8ms），匹配你的配置
            0.00003f, // leakage_converged从0.00005f降低，减慢收敛后泄漏
            0.03f, // leakage_diverged从0.05f降低，减少发散时的滤波器变化
            0.001f, // error_floor保留
            2.f, // error_ceil保留
            10000000.f // noise_gate从20075344f大幅降低，弱回声也能触发更新
    };
    // 粗滤波器：降低噪声门限+减慢更新率，避免大幅波动
    config.filter.coarse = {
            13, // length_blocks保留
            0.65f, // rate从0.7f降低，减慢粗滤波器更新，减少波动
            10000000.f // noise_gate同步降低
    };
    // 初始阶段滤波器：降低噪声门限，加快初始收敛
    config.filter.refined_initial = {
            12, // length_blocks保留
            0.003f, // leakage_converged从0.005f降低，加快初始收敛
            0.4f, // leakage_diverged从0.5f降低
            0.001f, // error_floor保留
            2.f, // error_ceil保留
            10000000.f // noise_gate同步降低
    };
    config.filter.coarse_initial = {
            12, // length_blocks保留
            0.85f, // rate从0.9f降低，减少初始阶段波动
            10000000.f // noise_gate同步降低
    };
    // **********************


    // 增强近端检测，避免后期误判
    config.suppressor.dominant_nearend_detection.enr_threshold = 0.1f;
    config.suppressor.use_subband_nearend_detection = true;

    // *******************
    // 基于你提供的Suppressor结构体调整
//    config.suppressor.nearend_average_blocks = 4; // 保留默认
//    // 核心：降低正常场景的掩蔽阈值，对弱回声更敏感
//    config.suppressor.normal_tuning = webrtc::EchoCanceller3Config::Suppressor::Tuning(
//            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.15f, 0.25f, 0.2f), // lf：enr从0.3/0.4→0.15/0.25
//            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.05f, 0.08f, 0.2f), // hf：enr从0.07/0.1→0.05/0.08
//            2.0f, // max_inc_factor保留
//            0.2f  // max_dec_factor_lf从0.25→0.2，提高低频抑制力度
//    );
//    // 近端场景阈值微调，避免过度抑制人声
//    config.suppressor.nearend_tuning = webrtc::EchoCanceller3Config::Suppressor::Tuning(
//            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(1.09f, 1.1f, 0.2f), // emr从0.3→0.2
//            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.1f, 0.25f, 0.2f), // hf：enr_suppress从0.3→0.25
//            2.0f,
//            0.25f
//    );
//    // 保留低频平滑，避免初始阶段失真
//    config.suppressor.lf_smoothing_during_initial_phase = true;
//    config.suppressor.last_permanent_lf_smoothing_band = 0;
//    config.suppressor.last_lf_smoothing_band = 5;
//    config.suppressor.last_lf_band = 5;
//    config.suppressor.first_hf_band = 8;
//    // 优化近端检测，避免误判导致回声残留
//    config.suppressor.dominant_nearend_detection = {
//            0.15f, // enr_threshold从0.25→0.15，更灵敏检测人声
//            10.f, // enr_exit_threshold保留
//            30.f, // snr_threshold保留
//            80, // hold_duration从50→80，延长近端状态保持时间
//            10, // trigger_threshold从12→10，更快触发近端检测
//            true, // use_during_initial_phase保留
//            true // use_unbounded_echo_spectrum保留
//    };
//    // 开启子带近端检测，精准识别各频段回声/人声
//    config.suppressor.use_subband_nearend_detection = true;
//    config.suppressor.subband_nearend_detection = {
//            1, // nearend_average_blocks保留
//            {1, 3}, // subband1从{1,1}→{1,3}，覆盖低频
//            {4, 6}, // subband2从{1,1}→{4,6}，覆盖中频
//            0.8f, // nearend_threshold从1.f→0.8f，降低检测阈值
//            1.f // snr_threshold保留
//    };
//    // 高频压制微调，避免高频回声残留
//    config.suppressor.high_bands_suppression = {
//            0.8f, // enr_threshold从1.f→0.8f，更灵敏压制高频回声
//            1.f, // max_gain_during_echo保留
//            400.f, // anti_howling_activation_threshold保留
//            0.9f // anti_howling_gain从1.f→0.9f，轻微压制啸叫
//    };
//    config.suppressor.floor_first_increase = 0.00001f;
//    config.suppressor.conservative_hf_suppression = false; // 关闭保守高频压制，避免残留
    // **************************

    webrtc::EchoCanceller3Factory aec_factory(config);

    aec3 = aec_factory.Create(
            SAMPLE_RATE,
            CHANNEL_NUM,
            CHANNEL_NUM);
//    aec3->SetAudioBufferDelay(DELAY_ESTIMATE);
    hp_filter = std::make_unique<webrtc::HighPassFilter>(
            SAMPLE_RATE, CHANNEL_NUM);
    remote_buffer = std::make_unique<webrtc::AudioBuffer>(
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM);
    near_buffer = std::make_unique<webrtc::AudioBuffer>(
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM);
    output_buffer = std::make_unique<webrtc::AudioBuffer>(
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM,
            SAMPLE_RATE, CHANNEL_NUM);

    vad_ = webrtc::CreateVad(webrtc::Vad::kVadNormal);
}

webrtc::EchoCanceller3Config ApmWrapper::GetAec3Config16k() {
    webrtc::EchoCanceller3Config aec3_config;
    // 验证并修正配置参数（WebRTC官方接口，必加）
    webrtc::EchoCanceller3Config::Validate(&aec3_config);

    // ===================== 基础缓冲配置（16k适配）=====================
    aec3_config.buffering.excess_render_detection_interval_blocks = 250;
    aec3_config.buffering.max_allowed_excess_render_blocks = 8;

    // ===================== 延迟配置（16k核心优化，降低延迟估计波动）=====================
//    aec3_config.delay.default_delay = 5;
//    aec3_config.delay.down_sampling_factor = 4;  // 16k下保持4，适配延迟估计
//    aec3_config.delay.num_filters = 5;
//    aec3_config.delay.delay_headroom_samples = 16;  // 16k调整：32k→16，匹配采样率
//    aec3_config.delay.hysteresis_limit_blocks = 1;
//    aec3_config.delay.fixed_capture_delay_samples = 16 * DELAY_ESTIMATE;  // 按实际硬件延迟设置，如16/32
//    aec3_config.delay.delay_estimate_smoothing = 0.85f;  // 16k调整：提高平滑度，降低波动
//    aec3_config.delay.delay_estimate_smoothing_delay_found = 0.85f;  // 16k调整
//    aec3_config.delay.delay_candidate_detection_threshold = 0.3f;  // 16k调整：提高阈值，减少虚假候选
//    aec3_config.delay.delay_selection_thresholds = {5, 20};
//    aec3_config.delay.use_external_delay_estimator = false;
//    aec3_config.delay.log_warning_on_delay_changes = false;
//    aec3_config.delay.render_alignment_mixing = {false, true, 5000.f, true};  // 16k调整：降低能量阈值
//    aec3_config.delay.capture_alignment_mixing = {false, true, 5000.f, false};  // 16k调整
//    aec3_config.delay.detect_pre_echo = true;

    // ===================== 滤波器配置（16k核心，降低更新激进性，保护人声）=====================
    // 精细滤波器（收敛后）：16k下大幅降低更新速度，避免低频基频失真
    aec3_config.filter.refined = {
            13,     // length_blocks：保持
            0.00001f,  // leakage_converged：16k调整，32k→0.00001f，更新更慢
            0.05f,  // leakage_diverged：保持
            0.001f, // error_floor：保持
            2.f,    // error_ceil：保持
            15000000.f  // noise_gate：16k调整，32k→15000000f，匹配16k能量规模
    };
    // 粗滤波器（收敛后）：16k下降低更新率
    aec3_config.filter.coarse = {
            13,     // length_blocks：保持
            0.6f,   // rate：16k调整，32k→0.6f，更新更慢
            15000000.f  // noise_gate：16k调整
    };
    // 精细滤波器（初始阶段）：16k下极致降低更新激进性，避免起步失真
    aec3_config.filter.refined_initial = {
            12,     // length_blocks：保持
            0.001f,  // leakage_converged：16k调整，32k→0.001f
            0.5f,   // leakage_diverged：保持
            0.001f, // error_floor：保持
            2.f,    // error_ceil：保持
            15000000.f  // noise_gate：16k调整
    };
    // 粗滤波器（初始阶段）：16k下降低更新率
    aec3_config.filter.coarse_initial = {
            12,     // length_blocks：保持
            0.8f,   // rate：16k调整，32k→0.8f
            15000000.f  // noise_gate：16k调整
    };
    aec3_config.filter.config_change_duration_blocks = 250;
    aec3_config.filter.initial_state_seconds = 2.5f;
    aec3_config.filter.coarse_reset_hangover_blocks = 25;
    aec3_config.filter.conservative_initial_phase = false;  // 关闭保守初始阶段，保护人声
    aec3_config.filter.enable_coarse_filter_output_usage = true;
    aec3_config.filter.use_linear_filter = true;  // 开启线性滤波器，16k下人声还原更重要
    aec3_config.filter.high_pass_filter_echo_reference = true;  // 16k调整：开启高通，过滤50/60Hz工频底噪
    aec3_config.filter.export_linear_aec_output = false;

    // ===================== ERLE配置（16k适配，限制低频消除强度）=====================
    aec3_config.erle.min = 1.2f;
    aec3_config.erle.max_l = 2.5f;  // 16k调整：32k→2.5f，大幅降低低频最大消除强度，保护人声基频
    aec3_config.erle.max_h = 1.5f;
    aec3_config.erle.onset_detection = false;  // 关闭起始检测，避免TTS突发导致的失真
    aec3_config.erle.num_sections = 1;
    aec3_config.erle.clamp_quality_estimate_to_zero = true;
    aec3_config.erle.clamp_quality_estimate_to_one = true;

    // ===================== 回声可听性（16k核心，减少TTS误判）=====================
    aec3_config.echo_audibility.low_render_limit = 4 * 32.f;  // 16k调整：能量规模减半
    aec3_config.echo_audibility.normal_render_limit = 32.f;   // 16k调整：32k→32f
    aec3_config.echo_audibility.floor_power = 2 * 32.f;       // 16k调整
    aec3_config.echo_audibility.audibility_threshold_lf = 18;  // 16k调整：提高低频阈值
    aec3_config.echo_audibility.audibility_threshold_mf = 25;  // 16k调整：大幅提高中频阈值（人声核心）
    aec3_config.echo_audibility.audibility_threshold_hf = 20;  // 16k调整：提高高频阈值
    aec3_config.echo_audibility.use_stationarity_properties = false;
    aec3_config.echo_audibility.use_stationarity_properties_at_init = false;

    // ===================== 渲染电平（16k适配，匹配能量规模）=====================
    aec3_config.render_levels.active_render_limit = 80.f;    // 16k调整
    aec3_config.render_levels.poor_excitation_render_limit = 120.f;  // 16k调整
    aec3_config.render_levels.poor_excitation_render_limit_ds8 = 15.f;  // 16k调整
    aec3_config.render_levels.render_power_gain_db = 0.f;

    // ===================== 回声消除控制（16k适配）=====================
    aec3_config.echo_removal_control.has_clock_drift = false;
    aec3_config.echo_removal_control.linear_and_stable_echo_path = false;  // 关闭线性假设，适配TTS+人声混合

    // ===================== 回声模型（16k适配，匹配能量规模）=====================
    aec3_config.echo_model.noise_floor_hold = 50;
    aec3_config.echo_model.min_noise_floor_power = 819200.f;  // 16k调整：能量规模减半
    aec3_config.echo_model.stationary_gate_slope = 10.f;
    aec3_config.echo_model.noise_gate_power = 13754.71f;     // 16k调整：减半
    aec3_config.echo_model.noise_gate_slope = 0.3f;
    aec3_config.echo_model.render_pre_window_size = 1;
    aec3_config.echo_model.render_post_window_size = 1;
    aec3_config.echo_model.model_reverb_in_nonlinear_mode = true;

    // ===================== 舒适噪声（保持默认）=====================
    aec3_config.comfort_noise.noise_floor_dbfs = -96.03406f;

    // ===================== 抑制器配置（16k核心，降低TTS抑制强度，保护人声）=====================
    // 正常场景调优：16k下大幅提高抑制阈值，几乎不抑制人声频段
    aec3_config.suppressor.normal_tuning = webrtc::EchoCanceller3Config::Suppressor::Tuning(
            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.6f, 0.7f, 0.3f),  // 低频：更高阈值
            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.4f, 0.5f, 0.3f),  // 高频：更高阈值
            2.0f,
            0.35f  // 16k调整：提高衰减系数，避免人声忽大忽小
    );
    // 近端场景调优：16k下极致保护人声，几乎不抑制
    aec3_config.suppressor.nearend_tuning = webrtc::EchoCanceller3Config::Suppressor::Tuning(
            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(2.0f, 2.1f, 0.3f),  // 低频：极致高阈值
            webrtc::EchoCanceller3Config::Suppressor::MaskingThresholds(0.8f, 1.0f, 0.3f),  // 高频：极致高阈值
            2.0f,
            0.35f
    );
    aec3_config.suppressor.lf_smoothing_during_initial_phase = true;
    aec3_config.suppressor.last_permanent_lf_smoothing_band = 0;
    aec3_config.suppressor.last_lf_smoothing_band = 3;  // 16k调整：减少低频平滑频段，保护基频
    aec3_config.suppressor.last_lf_band = 3;            // 16k调整：16k子带少，匹配实际频域
    aec3_config.suppressor.first_hf_band = 5;           // 16k调整：提高高频起始，减少人声细节抑制
    // 主导近端检测：16k下更灵敏检测人声，快速进入保护模式
    aec3_config.suppressor.dominant_nearend_detection.enr_threshold = 0.1f;    // 16k调整：更低阈值
    aec3_config.suppressor.dominant_nearend_detection.enr_exit_threshold = 20.f;  // 16k调整：更高退出阈值
    aec3_config.suppressor.dominant_nearend_detection.snr_threshold = 30.f;
    aec3_config.suppressor.dominant_nearend_detection.hold_duration = 100;    // 16k调整：更长保持时间
    aec3_config.suppressor.dominant_nearend_detection.trigger_threshold = 6;  // 16k调整：更快触发
    aec3_config.suppressor.dominant_nearend_detection.use_during_initial_phase = true;
    aec3_config.suppressor.dominant_nearend_detection.use_unbounded_echo_spectrum = true;
    // 子带近端检测：16k下开启，精准保护人声子带
    aec3_config.suppressor.use_subband_nearend_detection = true;
    aec3_config.suppressor.subband_nearend_detection.nearend_average_blocks = 1;
    aec3_config.suppressor.subband_nearend_detection.subband1 = {1, 2};  // 16k调整：匹配16k低频子带
    aec3_config.suppressor.subband_nearend_detection.subband2 = {3, 4};  // 16k调整：匹配16k中频子带
    aec3_config.suppressor.subband_nearend_detection.nearend_threshold = 0.7f;  // 16k调整：更灵敏
    aec3_config.suppressor.subband_nearend_detection.snr_threshold = 1.f;
    // 高频抑制：16k下降低强度，保护人声细节
    aec3_config.suppressor.high_bands_suppression.enr_threshold = 1.5f;
    aec3_config.suppressor.high_bands_suppression.max_gain_during_echo = 1.f;
    aec3_config.suppressor.high_bands_suppression.anti_howling_activation_threshold = 300.f;
    aec3_config.suppressor.high_bands_suppression.anti_howling_gain = 1.f;
    aec3_config.suppressor.floor_first_increase = 0.00001f;
    aec3_config.suppressor.conservative_hf_suppression = false;  // 关闭高频保守抑制，16k下细节更重要

    // ===================== 多通道（保持默认，单声道场景无影响）=====================
    aec3_config.multi_channel.detect_stereo_content = true;
    aec3_config.multi_channel.stereo_detection_threshold = 0.0f;
    aec3_config.multi_channel.stereo_detection_timeout_threshold_seconds = 300;
    aec3_config.multi_channel.stereo_detection_hysteresis_seconds = 2.0f;

    return aec3_config;
}

int ApmWrapper::ProcessReverseStreamAec3(short* data)
{
    webrtc::StreamConfig render_config(SAMPLE_RATE, CHANNEL_NUM);
    apm->ProcessReverseStream(
            reinterpret_cast<int16_t*>(data),
            render_config,
            render_config,
            reinterpret_cast<int16_t*>(data));



//    webrtc::StreamConfig stream_config(SAMPLE_RATE, CHANNEL_NUM);
//    remote_buffer->CopyFrom(data, stream_config);
////    remote_buffer->SplitIntoFrequencyBands();
//    aec3->AnalyzeRender(remote_buffer.get());
////    remote_buffer->MergeFrequencyBands();
    return 0;
}

int ApmWrapper::ProcessStreamAec3(short* data, int16_t* out)
{
    webrtc::StreamConfig capture_config(SAMPLE_RATE, CHANNEL_NUM);
    apm->ProcessStream(
            reinterpret_cast<int16_t*>(data),
            capture_config,
            capture_config,
            out);


    webrtc::AudioProcessingStats stats = apm->GetStatistics(true);

    // 处理 optional 值
    int delay_ms = stats.delay_median_ms.has_value() ? stats.delay_median_ms.value() : -1;
    float erle_db = stats.echo_return_loss_enhancement.has_value() ? stats.echo_return_loss_enhancement.value() : 0.0f;
    float erl_db = stats.echo_return_loss.has_value() ? stats.echo_return_loss.value() : 0.0f;

    // 打印到 logcat，标签为 "AECStats"
    __android_log_print(ANDROID_LOG_INFO, "AECStats",
                        "Delay: %d ms, ERLE: %.2f dB, ERL: %.2f dB",
                        delay_ms, erle_db, erl_db);

//    webrtc::Vad::Activity vad_activity = vad_->VoiceActivity(
//            data, FRAME_SIZE, SAMPLE_RATE);
//    LOGV("ProcessStreamAec3 VoiceActivity=%d", vad_activity);
//    // 增益，判断有人声时增益
//    if (vad_activity == webrtc::Vad::kActive) {
//        ProcessAdaptiveGain(data);
//    }
//    webrtc::StreamConfig stream_config(SAMPLE_RATE, CHANNEL_NUM);
//    webrtc::StreamConfig output_config(OUTPUT_SAMPLE_RATE, CHANNEL_NUM);
//    near_buffer->CopyFrom(data, stream_config);
//    aec3->AnalyzeCapture(near_buffer.get());
////    near_buffer->SplitIntoFrequencyBands();
//    hp_filter->Process(near_buffer.get(), true);
//    aec3->ProcessCapture(near_buffer.get(), false);
////    near_buffer->MergeFrequencyBands();
//    near_buffer->CopyTo(output_config, out);

    // 48k重采样率
//    near_buffer->CopyTo(stream_config, temp_48k_buf_);
//    size_t actual_out_len = 0;
//    int resample_ret = resampler_.Push(
//            temp_48k_buf_,    // 输入：48k处理后数据（480样本）
//            FRAME_SIZE,   // 输入长度：固定480个样本（10ms帧）
//            out,              // 输出：直接写入业务的out缓冲区（需提前分配足够空间）
//            OUTPUT_FRAME_SIZE,   // 输出缓冲区最大长度：固定160个样本（匹配16k 10ms帧）
//            actual_out_len    // 输出：实际转换后的样本数（引用返回）
//    );
//
//    if (resample_ret != 0 || actual_out_len != OUTPUT_FRAME_SIZE) {
//        memset(out, 0, OUTPUT_FRAME_SIZE * sizeof(int16_t)); // 异常时清空输出，避免脏数据
//        return -2; // 重采样失败返回特定非0值
//    }

    return 0;
}

// 处理音频流：输入含回声音频，返回处理结果
int ApmWrapper::ProcessStream(short* data, int16_t* out)
{
    int32_t ret = webrtc::WebRtcAecm_Process(
            aecmInst,
            data,
            nullptr,
            out,
            FRAME_SIZE,
            DELAY_ESTIMATE);
    return ret;
}

int ApmWrapper::ProcessReverseStream(short* data)
{
    int32_t ret = webrtc::WebRtcAecm_BufferFarend(aecmInst, data, FRAME_SIZE);
    return ret;
}

int ApmWrapper::SetAecLevel(int8_t level) {
    webrtc::AecmConfig config = {
            .cngMode = webrtc::AecmTrue,  // 启用舒适噪声生成（默认）
            .echoMode = level           // 回声消除模式（3为默认，0-4可调）
    };
    int32_t ret = webrtc::WebRtcAecm_set_config(aecmInst, config);
    return ret;
}

int ApmWrapper::ProcessAdaptiveGain(short* data)
{
    webrtc::AudioProcessing::Config::GainController2::AdaptiveDigital config;
    config.enabled = true;
    config.max_gain_db = 30.0f;          // 安静环境降低最大增益
    config.initial_gain_db = 8.0f;        // 初始增益 8dB
    config.max_gain_change_db_per_second = 2.0f;  // 更平缓的增益变化
    config.max_output_noise_level_dbfs = -50.0f;  // 最大输出噪声

    const int sample_rate_hz = SAMPLE_RATE;
    const int num_channels = 1;
    const size_t frame_length = FRAME_SIZE;

    static webrtc::ApmDataDumper apm_data_dumper(0);
    webrtc::AdaptiveDigitalGainController gain_controller(
            &apm_data_dumper,
            config,
            sample_rate_hz,
            num_channels
    );

    std::vector<float> input_frame(frame_length);
    std::vector<float> float_frame(frame_length);
    for (size_t i = 0; i < frame_length; ++i) {
        // 归一化转换：short -> float（[-32768, 32767] -> [-1.0, ~0.999969]）
        float_frame[i] = static_cast<float>(data[i]) / 32768.0f;
    }
    std::vector<float*> channel_ptrs(num_channels);
    channel_ptrs[0] = float_frame.data();

    webrtc::AudioFrameView<float> frame_view(
            channel_ptrs.data(),
            num_channels,
            frame_length
    );

    gain_controller.Process(
            frame_view,
            1.0f,   // 语音概率，由vad提供
            1.0f);    // 限幅器包络（通常为 1.0，由限幅器提供）

    for (size_t i = 0; i < frame_length; ++i) {
        float clamped_val = std::max(std::min(float_frame[i], 1.0f), -1.0f);
        data[i] = static_cast<short>(clamped_val * 32768.0f);
    }
    return 0;
}
