// ============================================================================
//
// AudioMilesStub.h
//
// On x64 builds, Miles Sound System (MSS64.DLL) is not available.
// Audio::install() returns immediately without initialising Miles on x64,
// so s_installed stays false and every per-frame AIL_* call-site is
// already guarded by "if (s_installed)".
//
// The macros below prevent any AIL_* symbol from reaching the linker on
// x64, so mss32.lib does not need to be listed as a linker input.
// Include this file immediately after FirstClientAudio.h (which pulls in
// mss.h) to override the dllimport declarations with safe no-ops.
//
// FUTURE WORK — Unreal audio migration:
//   Search for AUDIO_STUB across the codebase to find every site that
//   needs a real implementation wired to Unreal's audio engine.
//   The primary entry points are:
//     Audio::install()       — AudioMilesStub.h + Audio.cpp early-return
//     Audio::remove()        — no-op on x64, needs Unreal teardown
//     Audio::alter()         — per-frame update, needs Unreal tick
//     Audio::playSound(...)  — x64 silently drops sounds via s_installed guard
//
// ============================================================================

#pragma once

// Marker tag — grep for AUDIO_STUB to find all sites needing Unreal wiring.
#define AUDIO_STUB  // intentional no-op: replace with Unreal audio call

#ifdef _WIN64

// ---------------------------------------------------------------------------
// Void functions
// ---------------------------------------------------------------------------
#undef  AIL_startup
#define AIL_startup(...)                         ((void)0)
#define AIL_shutdown(...)                        ((void)0)
#define AIL_set_file_callbacks(...)              ((void)0)
#define AIL_serve(...)                           ((void)0)
#define AIL_lock(...)                            ((void)0)
#define AIL_unlock(...)                          ((void)0)
#undef  AIL_MSS_version
#define AIL_MSS_version(...)                     ((void)0)
#define AIL_digital_configuration(...)           ((void)0)
#define AIL_speaker_configuration(...)           ((void)0)
#define AIL_set_room_type(...)                   ((void)0)
#define AIL_set_3D_rolloff_factor(...)           ((void)0)
#define AIL_set_digital_master_volume_level(...) ((void)0)
#define AIL_set_digital_master_reverb_levels(...) ((void)0)
#define AIL_set_listener_3D_position(...)        ((void)0)
#define AIL_set_listener_3D_velocity_vector(...) ((void)0)
#define AIL_set_listener_3D_orientation(...)     ((void)0)
#define AIL_close_filter(...)                    ((void)0)
#define AIL_filter_property(...)                 (0L)
#define AIL_release_sample_handle(...)           ((void)0)
#define AIL_set_named_sample_file(...)           (0)
#define AIL_set_sample_file(...)                 (0)
#define AIL_set_sample_loop_block(...)           ((void)0)
#define AIL_set_sample_loop_count(...)           ((void)0)
#define AIL_register_EOS_callback(...)           ((void)0)
#define AIL_start_sample(...)                    ((void)0)
#define AIL_end_sample(...)                      ((void)0)
#define AIL_stop_sample(...)                     ((void)0)
#define AIL_set_sample_volume_levels(...)        ((void)0)
#define AIL_set_sample_reverb_levels(...)        ((void)0)
#define AIL_sample_volume_levels(...)            ((void)0)
#define AIL_sample_reverb_levels(...)            ((void)0)
#define AIL_set_sample_playback_rate(...)        ((void)0)
#define AIL_set_sample_ms_position(...)          ((void)0)
#define AIL_sample_ms_position(...)              ((void)0)
#define AIL_set_sample_position(...)             ((void)0)
#define AIL_set_sample_3D_position(...)          ((void)0)
#define AIL_set_sample_3D_velocity_vector(...)   ((void)0)
#define AIL_set_sample_3D_distances(...)         ((void)0)
#define AIL_set_sample_occlusion(...)            ((void)0)
#define AIL_set_sample_obstruction(...)          ((void)0)
#define AIL_close_stream(...)                    ((void)0)
#define AIL_start_stream(...)                    ((void)0)
#define AIL_pause_stream(...)                    ((void)0)
#define AIL_stream_ms_position(...)              ((void)0)
#define AIL_set_stream_ms_position(...)          ((void)0)
#define AIL_set_stream_loop_block(...)           ((void)0)
#define AIL_set_stream_loop_count(...)           ((void)0)
#define AIL_stream_volume_levels(...)            ((void)0)
#define AIL_WAV_info(...)                        (0L)

// ---------------------------------------------------------------------------
// Integer / scalar returning functions
// ---------------------------------------------------------------------------
#undef  AIL_get_preference
#define AIL_get_preference(...)                  (0L)
#define AIL_set_preference(...)                  (0L)
#define AIL_active_sample_count(...)             (0L)
#define AIL_digital_CPU_percent(...)             (0.0f)
#define AIL_digital_latency(...)                 (0L)
#define AIL_room_type(...)                       (0L)
#define AIL_get_timer_highest_delay(...)         (0.0f)
#define AIL_sample_status(...)                   (0U)
#define AIL_sample_playback_rate(...)            (0L)
#define AIL_sample_position(...)                 (0U)
#define AIL_stream_status(...)                   (0U)
#define AIL_file_type(...)                       (0L)
#define AIL_file_error(...)                      (0L)
#define AIL_find_filter(...)                     (0L)
#define AIL_register_stream_callback(...)        (0)

// ---------------------------------------------------------------------------
// Pointer / handle returning functions  (return null — checked at call sites)
// ---------------------------------------------------------------------------
#define AIL_set_redist_directory(...)            ((char*)"")
#define AIL_last_error(...)                      ((char*)"[Miles unavailable on x64]")
#define AIL_open_digital_driver(...)             ((HDIGDRIVER)0)
#define AIL_allocate_sample_handle(...)          ((HSAMPLE)0)
#define AIL_open_filter(...)                     ((HDRIVERSTATE)0)
#define AIL_open_stream(...)                     ((HSTREAM)0)
#define AIL_stream_sample_handle(...)            ((HSAMPLE)0)

#endif // _WIN64
