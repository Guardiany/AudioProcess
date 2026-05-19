cmake_minimum_required(VERSION 3.22.1)

# 开启调试dump（仅调试阶段用）
add_definitions(-DWEBRTC_APM_DEBUG_DUMP=1)

#项目名称
project("audio_processing")

find_package(Threads REQUIRED)

# 1. 定义__ARM_NEON__宏（让头文件的声明生效）
add_definitions(-DWEBRTC_HAS_NEON)
add_definitions(-DWEBRTC_ARCH_ARM64)
add_definitions(-DWEBRTC_POSIX)
add_definitions(-DWEBRTC_ANDROID)
add_definitions(-DPFFFT_ENABLE_NEON)
add_definitions(-DWEBRTC_EXTERNAL_JSON)

# 3. 设置编译选项（适配 WebRTC 要求）
set(CMAKE_CXX_STANDARD 17)  # WebRTC AEC3 依赖 C++17
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# 编译选项
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} \
    -Wall -Wextra -Wunused-parameter \
    -fno-rtti -fno-exceptions \
    -ffunction-sections -fdata-sections \
    -fvisibility=hidden -fvisibility-inlines-hidden")
# 链接选项（减小体积）
set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} \
    -Wl,--gc-sections \
    -Wl,--build-id=none")
# 生成位置无关代码（动态库必需）
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# 4. 定义源码根目录（方便后续路径引用）
set(WEBRTC_ROOT_DIR ${CMAKE_SOURCE_DIR})


# 添加 JNI 接口源文件
set(JNI_SRC
        ${WEBRTC_ROOT_DIR}/android_webrtc_aec3_wrapper.cpp
)

# 源文件列表
file(GLOB_RECURSE WEBRTC_SRC
  ${WEBRTC_ROOT_DIR}/apm.cc
  ${WEBRTC_ROOT_DIR}/api/audio/audio_frame.cc
  ${WEBRTC_ROOT_DIR}/api/audio/channel_layout.cc
  ${WEBRTC_ROOT_DIR}/api/audio/echo_canceller3_config.cc
  ${WEBRTC_ROOT_DIR}/api/audio/echo_canceller3_factory.cc
  ${WEBRTC_ROOT_DIR}/api/rtp_headers.cc
  ${WEBRTC_ROOT_DIR}/api/rtp_packet_info.cc
  ${WEBRTC_ROOT_DIR}/api/task_queue/task_queue_base.cc
  ${WEBRTC_ROOT_DIR}api/task_queue/default_task_queue_factory_stdlib.cc
  ${WEBRTC_ROOT_DIR}/api/units/data_rate.cc
  ${WEBRTC_ROOT_DIR}/api/units/data_size.cc
  ${WEBRTC_ROOT_DIR}/api/units/frequency.cc
  ${WEBRTC_ROOT_DIR}/api/units/time_delta.cc
  ${WEBRTC_ROOT_DIR}/api/units/timestamp.cc
  ${WEBRTC_ROOT_DIR}/api/video/color_space.cc
  ${WEBRTC_ROOT_DIR}/api/video/hdr_metadata.cc
  ${WEBRTC_ROOT_DIR}/api/video/video_content_type.cc
  ${WEBRTC_ROOT_DIR}/api/video/video_timing.cc
  ${WEBRTC_ROOT_DIR}/audio/utility/audio_frame_operations.cc
  ${WEBRTC_ROOT_DIR}/audio/utility/channel_mixer.cc
  ${WEBRTC_ROOT_DIR}/audio/utility/channel_mixing_matrix.cc
  ${WEBRTC_ROOT_DIR}/common_audio/audio_converter.cc
  ${WEBRTC_ROOT_DIR}/common_audio/audio_util.cc
  ${WEBRTC_ROOT_DIR}/common_audio/channel_buffer.cc
  ${WEBRTC_ROOT_DIR}/common_audio/cross_correlation_neon.c
  ${WEBRTC_ROOT_DIR}/common_audio/downsample_fast_neon.c
  ${WEBRTC_ROOT_DIR}/common_audio/fir_filter_c.cc
  ${WEBRTC_ROOT_DIR}/common_audio/fir_filter_factory.cc
  ${WEBRTC_ROOT_DIR}/common_audio/fir_filter_neon.cc
  ${WEBRTC_ROOT_DIR}/common_audio/real_fourier.cc
  ${WEBRTC_ROOT_DIR}/common_audio/real_fourier_ooura.cc
  ${WEBRTC_ROOT_DIR}/common_audio/resampler/push_resampler.cc
  ${WEBRTC_ROOT_DIR}/common_audio/resampler/push_sinc_resampler.cc
  ${WEBRTC_ROOT_DIR}/common_audio/resampler/resampler.cc
  ${WEBRTC_ROOT_DIR}/common_audio/resampler/sinc_resampler.cc
  ${WEBRTC_ROOT_DIR}/common_audio/resampler/sinc_resampler_neon.cc
  ${WEBRTC_ROOT_DIR}/common_audio/ring_buffer.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/auto_corr_to_refl_coef.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/auto_correlation.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/complex_fft.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/copy_set_operations.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/cross_correlation.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/complex_bit_reverse.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/division_operations.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/dot_product_with_scale.cc
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/downsample_fast.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/energy.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/filter_ar.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/filter_ma_fast_q12.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/get_hanning_window.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/get_scaling_square.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/ilbc_specific_functions.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/levinson_durbin.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/lpc_to_refl_coef.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/min_max_operations_neon.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/min_max_operations.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/randomization_functions.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/real_fft.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/refl_coef_to_lpc.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/resample.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/resample_48khz.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/resample_by_2.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/resample_by_2_internal.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/resample_fractional.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/spl_init.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/spl_inl.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/spl_sqrt.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/splitting_filter.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/sqrt_of_one_minus_x_squared.c
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/vector_scaling_operations.c
  ${WEBRTC_ROOT_DIR}/common_audio/smoothing_filter.cc
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/ooura/fft_size_128/ooura_fft.cc
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/ooura/fft_size_128/ooura_fft_neon.cc
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/ooura/fft_size_256/fft4g.cc
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/spl_sqrt_floor/spl_sqrt_floor.c
  ${WEBRTC_ROOT_DIR}/common_audio/vad/vad.cc
  ${WEBRTC_ROOT_DIR}/common_audio/vad/vad_core.c
  ${WEBRTC_ROOT_DIR}/common_audio/vad/vad_filterbank.c
  ${WEBRTC_ROOT_DIR}/common_audio/vad/vad_gmm.c
  ${WEBRTC_ROOT_DIR}/common_audio/vad/vad_sp.c
  ${WEBRTC_ROOT_DIR}/common_audio/vad/webrtc_vad.c
  ${WEBRTC_ROOT_DIR}/common_audio/wav_file.cc
  ${WEBRTC_ROOT_DIR}/common_audio/wav_header.cc
  ${WEBRTC_ROOT_DIR}/common_audio/window_generator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_coding/codecs/isac/main/source/filter_functions.c
  ${WEBRTC_ROOT_DIR}/modules/audio_coding/codecs/isac/main/source/isac_vad.c
  ${WEBRTC_ROOT_DIR}/modules/audio_coding/codecs/isac/main/source/pitch_estimator.c
  ${WEBRTC_ROOT_DIR}/modules/audio_coding/codecs/isac/main/source/pitch_filter.c
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/adaptive_fir_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/adaptive_fir_filter_erl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/aec3_common.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/aec3_fft.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/aec_state.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/alignment_mixer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/api_call_jitter_metrics.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/block_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/block_delay_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/block_framer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/block_processor.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/block_processor_metrics.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/clockdrift_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/coarse_filter_update_gain.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/comfort_noise_generator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/config_selector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/decimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/dominant_nearend_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/downsampled_render_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_audibility.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_canceller3.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_path_delay_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_path_variability.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_remover.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/echo_remover_metrics.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/erl_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/erle_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/fft_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/filter_analyzer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/frame_blocker.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/fullband_erle_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/matched_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/matched_filter_lag_aggregator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/moving_average.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/multi_channel_content_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/refined_filter_update_gain.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/render_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/render_delay_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/render_delay_controller.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/render_delay_controller_metrics.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/render_signal_analyzer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/residual_echo_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/reverb_decay_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/reverb_frequency_response.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/reverb_model.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/reverb_model_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/signal_dependent_erle_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/spectrum_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/stationarity_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/subband_erle_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/subband_nearend_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/subtractor.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/subtractor_output.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/subtractor_output_analyzer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/suppression_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/suppression_gain.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3/transparent_mode.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec_dump/null_aec_dump_factory.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aecm/aecm_core.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aecm/aecm_core_neon.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aecm/aecm_core_c.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aecm/echo_control_mobile.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/agc.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/agc_manager_direct.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/legacy/analog_agc.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/legacy/digital_agc.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/loudness_histogram.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/utility.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/adaptive_digital_gain_applier.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/adaptive_digital_gain_controller.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/biquad_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/clipping_predictor.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/clipping_predictor_level_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/cpu_features.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/fixed_digital_level_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/gain_applier.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/input_volume_controller.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/input_volume_stats_reporter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/interpolated_gain_curve.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/limiter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/noise_level_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/auto_correlation.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/features_extraction.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/lp_residual.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/pitch_search.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/pitch_search_internal.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/rnn.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/rnn_fc.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/rnn_gru.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/spectral_features.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad/spectral_features_internal.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/saturation_protector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/saturation_protector_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/speech_level_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/speech_probability_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/vad_wrapper.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/audio_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/audio_processing_builder_impl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/audio_processing_impl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/capture_levels_adjuster/audio_samples_scaler.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/capture_levels_adjuster/capture_levels_adjuster.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/echo_control_mobile_impl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/gain_control_impl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/gain_controller2.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/high_pass_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/include/aec_dump.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/include/audio_frame_proxies.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/include/audio_processing.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/include/audio_processing_statistics.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/logging/apm_data_dumper.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/fast_math.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/histograms.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/noise_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/noise_suppressor.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/ns_fft.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/prior_signal_model.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/prior_signal_model_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/quantile_noise_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/signal_model.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/signal_model_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/speech_probability_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/suppression_params.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns/wiener_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/optionally_built_submodule_creators.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/rms_level.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/splitting_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/three_band_filter_bank.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/moving_moments.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/transient_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/transient_suppressor_impl.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/voice_probability_delay_unit.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/wpd_node.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient/wpd_tree.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/utility/cascaded_biquad_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/utility/delay_estimator.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/utility/delay_estimator_wrapper.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/utility/pffft_wrapper.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/gmm.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/pitch_based_vad.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/pitch_internal.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/pole_zero_filter.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/standalone_vad.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/vad_audio_proc.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/vad_circular_buffer.cc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad/voice_activity_detector.cc
  ${WEBRTC_ROOT_DIR}/modules/third_party/fft/fft.c
  ${WEBRTC_ROOT_DIR}/rtc_base/checks.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/containers/flat_tree.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/deprecated/recursive_critical_section.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/event.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/event_tracer.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/experiments/field_trial_list.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/experiments/field_trial_parser.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/experiments/field_trial_units.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/experiments/struct_parameters_parser.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/logging.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/memory/aligned_malloc.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/numerics/event_based_exponential_moving_average.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/numerics/exp_filter.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/numerics/moving_average.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/platform_thread.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/platform_thread_types.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/race_checker.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/string_encode.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/string_to_number.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/string_utils.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/strings/string_builder.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/strings/string_format.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/synchronization/sequence_checker_internal.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/synchronization/yield.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/synchronization/yield_policy.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/system/file_wrapper.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/system/warn_current_thread_is_deadlocked.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/system_time.cc
  ${WEBRTC_ROOT_DIR}/rtc_base/time_utils.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/clock.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/cpu_features.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/cpu_features_linux.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/cpu_info.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/denormal_disabler.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/field_trial.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/metrics.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/rtp_to_ntp_estimator.cc
  ${WEBRTC_ROOT_DIR}/system_wrappers/source/sleep.cc
  ${WEBRTC_ROOT_DIR}/third_party/pffft/src/pffft.c
  ${WEBRTC_ROOT_DIR}/third_party/pffft/src/pffft_common.c
  ${WEBRTC_ROOT_DIR}/third_party/rnnoise/src/rnn_vad_weights.cc
)

# 合并所有源文件
set(ALL_SOURCES ${JNI_SRC} ${WEBRTC_SRC})

# 包含目录
include_directories(
  ${WEBRTC_ROOT_DIR}
  ${WEBRTC_ROOT_DIR}/absl
  ${WEBRTC_ROOT_DIR}/api
  ${WEBRTC_ROOT_DIR}/api/audio
  ${WEBRTC_ROOT_DIR}/api/task_queue
  ${WEBRTC_ROOT_DIR}/api/units
  ${WEBRTC_ROOT_DIR}/api/video
  ${WEBRTC_ROOT_DIR}/audio/utility
  ${WEBRTC_ROOT_DIR}/common_audio
  ${WEBRTC_ROOT_DIR}/common_audio/resampler
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing
  ${WEBRTC_ROOT_DIR}/common_audio/signal_processing/include
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/ooura/fft_size_128
  ${WEBRTC_ROOT_DIR}/common_audio/third_party/ooura/fft_size_256
  ${WEBRTC_ROOT_DIR}/common_audio/vad
  ${WEBRTC_ROOT_DIR}/modules/audio_coding/codecs/isac/main/source
  ${WEBRTC_ROOT_DIR}/modules/audio_processing
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aec3
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/aecm
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc/legacy
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/agc2/rnn_vad
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/capture_levels_adjuster
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/include
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/logging
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/ns
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/transient
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/utility
  ${WEBRTC_ROOT_DIR}/modules/audio_processing/vad
  ${WEBRTC_ROOT_DIR}/modules/third_party/fft
  ${WEBRTC_ROOT_DIR}/rtc_base
  ${WEBRTC_ROOT_DIR}/rtc_base/containers
  ${WEBRTC_ROOT_DIR}/rtc_base/deprecated
  ${WEBRTC_ROOT_DIR}/rtc_base/experiments
  ${WEBRTC_ROOT_DIR}/rtc_base/memory
  ${WEBRTC_ROOT_DIR}/rtc_base/numerics
  ${WEBRTC_ROOT_DIR}/rtc_base/strings
  ${WEBRTC_ROOT_DIR}/rtc_base/synchronization
  ${WEBRTC_ROOT_DIR}/rtc_base/system
  ${WEBRTC_ROOT_DIR}/third_party/pffft/src
  ${WEBRTC_ROOT_DIR}/third_party/pffft/src/simd
  ${WEBRTC_ROOT_DIR}/third_party/rnnoise/src
  ${WEBRTC_ROOT_DIR}/third_party/jsoncpp
)

# 添加动态库（包含 JNI 接口）
add_library(audio_processing SHARED ${ALL_SOURCES})

# 设置目标属性
set_target_properties(audio_processing PROPERTIES
  POSITION_INDEPENDENT_CODE ON)

message(STATUS "构建静态库: audio_processing")

find_library(
        log-lib
        log  # Android 日志库
    )

target_link_libraries(
        audio_processing
        Threads::Threads
        ${log-lib}  # 链接日志库
        android  # Android 系统库
    )
