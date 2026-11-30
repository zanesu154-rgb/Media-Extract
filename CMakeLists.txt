
# ============================================================
# YtdlpGuiRelease_2.0
# Qt 6.8.3 + C++20 + Visual Studio 2026
#
# Version: 0.5.2
#
# 本版本：
# - 保留现有 Qt Widgets 主窗口
# - 保留 yt-dlp 视频解析引擎
# - 新增 yt-dlp 视频下载引擎
# - 保留 Noto Sans SC 字体资源
# - 保留独立 FontTest 测试程序
# ============================================================

cmake_minimum_required(VERSION 3.21)

# ============================================================
# MSVC 调试信息与热重载配置
# ============================================================

if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)

    set(
        CMAKE_MSVC_DEBUG_INFORMATION_FORMAT
        "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>"
    )
endif()

# ============================================================
# 项目设置
# ============================================================

project(YtdlpGuiRelease_2.0
    VERSION 0.6.3
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt 自动元对象编译
#
# 两个引擎均使用 Q_OBJECT。
# AUTOMOC 会处理相关头文件并生成 Qt 元对象代码。
set(CMAKE_AUTOMOC ON)

# ============================================================
# Qt 配置
# ============================================================

find_package(Qt6 6.8.3 REQUIRED COMPONENTS Widgets)

# ============================================================
# 字体资源路径
# ============================================================

set(FONT_SOURCE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/resources/fonts"
)

set(FONT_OUTPUT_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/resources/fonts"
)

if(NOT EXISTS "${FONT_SOURCE_DIR}/NotoSansSC[wght].ttf")
    message(FATAL_ERROR
        "Noto Sans SC font file was not found."
    )
endif()

if(NOT EXISTS "${FONT_SOURCE_DIR}/OFL.txt")
    message(FATAL_ERROR
        "Noto Sans SC OFL license was not found."
    )
endif()

file(MAKE_DIRECTORY "${FONT_OUTPUT_DIR}")

configure_file(
    "${FONT_SOURCE_DIR}/NotoSansSC[wght].ttf"
    "${FONT_OUTPUT_DIR}/NotoSansSC[wght].ttf"
    COPYONLY
)

configure_file(
    "${FONT_SOURCE_DIR}/OFL.txt"
    "${FONT_OUTPUT_DIR}/OFL.txt"
    COPYONLY
)

# Value-only format policy shared by the GUI and offline regression tests.
# No Qt Widgets, yt-dlp process or credentials are needed by this target.
add_library(format_selection_policy STATIC
    src/domain/FormatSelectionPolicy.cpp
    src/domain/FormatSelectionPolicy.h
    src/domain/VideoAudioSelector.h
    src/domain/DownloadOptionValidation.h
    src/domain/AutomaticFormatSort.h
)
target_link_libraries(format_selection_policy PUBLIC Qt6::Core)
if(MSVC)
    target_compile_options(format_selection_policy PRIVATE /utf-8)
endif()

# Standalone lifecycle contract; intentionally not linked into the GUI yet.
add_library(session_item_lifecycle STATIC
    src/domain/SessionItemLifecycle.cpp
    src/domain/SessionItemLifecycle.h
)
target_link_libraries(session_item_lifecycle PUBLIC Qt6::Core)
if(MSVC)
    target_compile_options(session_item_lifecycle PRIVATE /utf-8)
endif()

# Standalone request snapshot; no engine/UI integration in G1-03b.
add_library(download_request STATIC
    src/domain/DownloadRequest.cpp
    src/domain/DownloadRequest.h
    src/domain/VideoAudioSelector.h
)
target_link_libraries(download_request PUBLIC Qt6::Core)
if(MSVC)
    target_compile_options(download_request PRIVATE /utf-8)
endif()

# In-memory serial owner only; intentionally not linked into the GUI.
add_library(serial_download_session STATIC
    src/application/SerialDownloadSession.cpp
    src/application/SerialDownloadSession.h
)
target_link_libraries(serial_download_session PUBLIC download_request session_item_lifecycle)
if(MSVC)
    target_compile_options(serial_download_session PRIVATE /utf-8)
endif()

# Pure configuration mapper. Do not add the Q_OBJECT engine header as a
# target source: this library does not build/instantiate the process engine.
add_library(download_request_mapper STATIC
    src/infrastructure/ytdlp/DownloadRequestMapper.cpp
    src/infrastructure/ytdlp/DownloadRequestMapper.h
    src/infrastructure/ytdlp/DownloadRequestCapture.cpp
    src/infrastructure/ytdlp/DownloadRequestCapture.h
)
target_link_libraries(download_request_mapper PUBLIC download_request)
if(MSVC)
    target_compile_options(download_request_mapper PRIVATE /utf-8)
endif()

# Semantic event router, isolated from the real engine and GUI.
add_library(download_event_router STATIC
    src/application/DownloadEventRouter.cpp
    src/application/DownloadEventRouter.h
)
target_link_libraries(download_event_router PUBLIC serial_download_session)
if(MSVC)
    target_compile_options(download_event_router PRIVATE /utf-8)
endif()

# Real Qt signal adapter, standalone only. The production executable deliberately
# keeps its existing engine sources and does not link this target.
add_library(download_signal_bridge STATIC
    src/infrastructure/ytdlp/DownloadSignalBridge.cpp
    src/infrastructure/ytdlp/DownloadSignalBridge.h
    core/YtDlpDownloadEngine.cpp
    core/YtDlpDownloadEngine.h
)
target_link_libraries(download_signal_bridge PUBLIC download_event_router PRIVATE format_selection_policy)
if(MSVC)
    target_compile_options(download_signal_bridge PRIVATE /utf-8)
endif()

# Standalone unauthenticated single-attempt owner; not linked into the GUI.
add_library(single_download_execution STATIC
    src/infrastructure/ytdlp/SingleDownloadExecution.cpp
    src/infrastructure/ytdlp/SingleDownloadExecution.h
)
target_link_libraries(single_download_execution PUBLIC download_signal_bridge download_request_mapper)
if(MSVC)
    target_compile_options(single_download_execution PRIVATE /utf-8)
endif()

# In-memory credential protocol only; no paths/secrets/process or GUI link.
add_library(credential_lease STATIC src/domain/CredentialLease.cpp src/domain/CredentialLease.h)
target_link_libraries(credential_lease PUBLIC Qt6::Core)
if(MSVC)
    target_compile_options(credential_lease PRIVATE /utf-8)
endif()

add_library(credential_lease_manager STATIC
    src/application/CredentialLeaseManager.cpp src/application/CredentialLeaseManager.h)
target_link_libraries(credential_lease_manager PUBLIC credential_lease)
if(MSVC)
    target_compile_options(credential_lease_manager PRIVATE /utf-8)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(inspection_process_tests tests/InspectionProcessTests.cpp core/YtDlpEngine.cpp core/YtDlpEngine.h)
    target_link_libraries(inspection_process_tests PRIVATE format_selection_policy download_request_mapper Qt6::Core)
    if(MSVC)
        target_compile_options(inspection_process_tests PRIVATE /utf-8)
    endif()
    add_test(NAME inspection_process COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:inspection_process_tests>)
    add_executable(invocation_arguments_tests tests/InvocationArgumentsTests.cpp)
    target_link_libraries(invocation_arguments_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(invocation_arguments_tests PRIVATE /utf-8)
    endif()
    add_test(NAME invocation_arguments COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:invocation_arguments_tests>)
    add_executable(mixed_pending_tests tests/MixedPendingTests.cpp)
    target_link_libraries(mixed_pending_tests PRIVATE download_request_mapper Qt6::Widgets)
    if(MSVC)
        target_compile_options(mixed_pending_tests PRIVATE /utf-8)
    endif()
    add_test(NAME mixed_pending COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen" $<TARGET_FILE:mixed_pending_tests>)
    add_executable(exact_format_preparation_tests tests/ExactFormatPreparationTests.cpp)
    target_link_libraries(exact_format_preparation_tests PRIVATE format_selection_policy)
    if(MSVC)
        target_compile_options(exact_format_preparation_tests PRIVATE /utf-8)
    endif()
    add_test(NAME exact_format_preparation COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:exact_format_preparation_tests>)
    add_executable(pending_batch_panel_tests tests/PendingBatchPanelTests.cpp)
    target_link_libraries(pending_batch_panel_tests PRIVATE download_request Qt6::Widgets)
    if(MSVC)
        target_compile_options(pending_batch_panel_tests PRIVATE /utf-8)
    endif()
    add_test(NAME pending_batch_panel COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:pending_batch_panel_tests>)
    add_executable(batch_input_confirmation_tests tests/BatchInputConfirmationTests.cpp)
    target_link_libraries(batch_input_confirmation_tests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(batch_input_confirmation_tests PRIVATE /utf-8)
    endif()
    add_test(NAME batch_input_confirmation COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:batch_input_confirmation_tests>)
    add_executable(r08_offline_expansion_fixture tests/OfflinePlaylistExpansionFixture.cpp)
    target_link_libraries(r08_offline_expansion_fixture PRIVATE Qt6::Core)
    add_executable(offline_playlist_expansion_tests tests/OfflinePlaylistExpansionTests.cpp)
    target_link_libraries(offline_playlist_expansion_tests PRIVATE Qt6::Widgets download_signal_bridge)
    add_dependencies(offline_playlist_expansion_tests r08_offline_expansion_fixture)
    if(MSVC)
        target_compile_options(r08_offline_expansion_fixture PRIVATE /utf-8)
        target_compile_options(offline_playlist_expansion_tests PRIVATE /utf-8)
    endif()
    add_test(NAME offline_playlist_expansion COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_expansion_tests> $<TARGET_FILE:r08_offline_expansion_fixture>)
    set_tests_properties(offline_playlist_expansion PROPERTIES TIMEOUT 15)
    add_executable(url_input_edit_tests tests/UrlInputEditTests.cpp)
    target_link_libraries(url_input_edit_tests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(url_input_edit_tests PRIVATE /utf-8)
    endif()
    add_test(NAME url_input_edit COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:url_input_edit_tests>)
    add_executable(home_download_workspace_tests tests/HomeDownloadWorkspaceTests.cpp)
    target_link_libraries(home_download_workspace_tests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(home_download_workspace_tests PRIVATE /utf-8)
    endif()
    add_test(NAME home_download_workspace COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:home_download_workspace_tests>)
    add_executable(collapsible_section_tests tests/CollapsibleSectionTests.cpp)
    target_link_libraries(collapsible_section_tests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(collapsible_section_tests PRIVATE /utf-8)
    endif()
    add_test(NAME collapsible_section COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:collapsible_section_tests>)
    add_executable(current_queue_panel_tests tests/CurrentQueuePanelTests.cpp)
    target_link_libraries(current_queue_panel_tests PRIVATE download_request Qt6::Widgets)
    if(MSVC)
        target_compile_options(current_queue_panel_tests PRIVATE /utf-8)
    endif()
    add_test(NAME current_queue_panel COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:current_queue_panel_tests>)
    add_executable(current_queue_overview_tests tests/CurrentQueueOverviewTests.cpp)
    target_link_libraries(current_queue_overview_tests PRIVATE download_request)
    if(MSVC)
        target_compile_options(current_queue_overview_tests PRIVATE /utf-8)
    endif()
    add_test(NAME current_queue_overview COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:current_queue_overview_tests>)
    add_executable(current_video_title_tests tests/CurrentVideoTitleTests.cpp)
    target_link_libraries(current_video_title_tests PRIVATE single_download_execution)
    if(MSVC)
        target_compile_options(current_video_title_tests PRIVATE /utf-8)
    endif()
    add_test(NAME current_video_title COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:current_video_title_tests>)
    add_executable(playlist_selection_session_tests tests/PlaylistSelectionSessionTests.cpp)
    target_link_libraries(playlist_selection_session_tests PRIVATE download_request format_selection_policy)
    add_test(NAME playlist_selection_session COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:playlist_selection_session_tests>)
    add_executable(playlist_selection_process_tests tests/PlaylistSelectionProcessTests.cpp)
    target_link_libraries(playlist_selection_process_tests PRIVATE format_selection_policy)
    add_test(NAME playlist_selection_process COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:playlist_selection_process_tests>)
    set_tests_properties(playlist_selection_process PROPERTIES TIMEOUT 40)
    add_executable(batch_url_input_tests tests/BatchUrlInputTests.cpp)
    target_link_libraries(batch_url_input_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(batch_url_input_tests PRIVATE /utf-8)
    endif()
    add_test(NAME batch_url_input COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:batch_url_input_tests>)
    add_executable(processor_status_text_tests tests/ProcessorStatusTextTests.cpp)
    target_link_libraries(processor_status_text_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(processor_status_text_tests PRIVATE /utf-8)
    endif()
    add_test(NAME processor_status_text COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:processor_status_text_tests>)
    add_executable(batch_download_queue_tests tests/BatchDownloadQueueTests.cpp)
    target_link_libraries(batch_download_queue_tests PRIVATE download_request)
    if(MSVC)
        target_compile_options(batch_download_queue_tests PRIVATE /utf-8)
    endif()
    add_test(NAME batch_download_queue COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:batch_download_queue_tests>)
    add_executable(engine_signal_fence_tests tests/EngineSignalFenceTests.cpp)
    target_link_libraries(engine_signal_fence_tests PRIVATE download_signal_bridge)
    if(MSVC)
        target_compile_options(engine_signal_fence_tests PRIVATE /utf-8)
    endif()
    add_test(NAME engine_signal_fence COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:engine_signal_fence_tests>)
    add_executable(download_completion_gate_tests tests/DownloadCompletionGateTests.cpp)
    if(MSVC)
        target_compile_options(download_completion_gate_tests PRIVATE /utf-8)
    endif()
    add_test(NAME download_completion_gate COMMAND download_completion_gate_tests)
    add_executable(batch_dispatch_gate_tests tests/BatchDispatchGateTests.cpp)
    target_link_libraries(batch_dispatch_gate_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(batch_dispatch_gate_tests PRIVATE /utf-8)
    endif()
    add_test(NAME batch_dispatch_gate COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:batch_dispatch_gate_tests>)
    add_executable(download_admission_tests tests/DownloadAdmissionTests.cpp)
    target_link_libraries(download_admission_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(download_admission_tests PRIVATE /utf-8)
    endif()
    add_test(NAME download_admission COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:download_admission_tests>)
    add_executable(download_request_capture_tests tests/DownloadRequestCaptureTests.cpp)
    target_link_libraries(download_request_capture_tests PRIVATE download_request_mapper)
    if(MSVC)
        target_compile_options(download_request_capture_tests PRIVATE /utf-8)
    endif()
    add_test(NAME download_request_capture COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:download_request_capture_tests>)
    add_executable(quality_startup_default_tests tests/QualityStartupDefaultTests.cpp src/presentation/QualityStartupDefault.h)
    target_link_libraries(quality_startup_default_tests PRIVATE Qt6::Widgets)
    add_test(NAME quality_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:quality_startup_default_tests>)
    add_executable(container_startup_default_tests tests/ContainerStartupDefaultTests.cpp src/presentation/ContainerStartupDefault.h)
    target_link_libraries(container_startup_default_tests PRIVATE Qt6::Widgets)
    add_test(NAME container_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:container_startup_default_tests>)
    add_executable(mode_startup_default_tests tests/ModeStartupDefaultTests.cpp src/presentation/ModeStartupDefault.h)
    target_link_libraries(mode_startup_default_tests PRIVATE Qt6::Widgets)
    add_test(NAME mode_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:mode_startup_default_tests>)
    add_executable(subtitle_startup_default_tests tests/SubtitleStartupDefaultTests.cpp src/presentation/SubtitleStartupDefault.h)
    target_link_libraries(subtitle_startup_default_tests PRIVATE Qt6::Core)
    add_test(NAME subtitle_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:subtitle_startup_default_tests>)
    add_executable(post_processing_startup_default_tests tests/PostProcessingStartupDefaultTests.cpp src/presentation/PostProcessingStartupDefault.h)
    target_link_libraries(post_processing_startup_default_tests PRIVATE Qt6::Core)
    add_test(NAME post_processing_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:post_processing_startup_default_tests>)
    add_executable(playlist_startup_default_tests tests/PlaylistStartupDefaultTests.cpp src/presentation/PlaylistStartupDefault.h)
    target_link_libraries(playlist_startup_default_tests PRIVATE Qt6::Core)
    add_test(NAME playlist_startup_default COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:playlist_startup_default_tests>)
    add_executable(parsed_fps_filter_tests tests/ParsedFpsFilterTests.cpp src/presentation/ParsedFpsFilter.h)
    target_link_libraries(parsed_fps_filter_tests PRIVATE format_selection_policy Qt6::Widgets)
    if(MSVC)
        target_compile_options(parsed_fps_filter_tests PRIVATE /utf-8)
    endif()
    add_test(NAME parsed_fps_filter COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:parsed_fps_filter_tests>)
    add_executable(runtime_log_window_tests tests/RuntimeLogWindowTests.cpp core/RuntimeLogWindow.h)
    target_link_libraries(runtime_log_window_tests PRIVATE Qt6::Widgets)
    if(MSVC)
        target_compile_options(runtime_log_window_tests PRIVATE /utf-8)
    endif()
    add_test(NAME runtime_log_window COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:runtime_log_window_tests>)
    if(WIN32)
        add_executable(fictional_consumer_sharing_tests tests/FictionalConsumerSharingTests.cpp)
        target_link_libraries(fictional_consumer_sharing_tests PRIVATE Qt6::Core)
        if(MSVC)
            target_compile_options(fictional_consumer_sharing_tests PRIVATE /utf-8)
        endif()
        add_test(NAME fictional_consumer_sharing COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:fictional_consumer_sharing_tests>)
        set_tests_properties(fictional_consumer_sharing PROPERTIES TIMEOUT 60)
        add_executable(credential_resource_composition_tests tests/CredentialResourceCompositionTests.cpp)
        target_link_libraries(credential_resource_composition_tests PRIVATE credential_lease_manager)
        if(MSVC)
            target_compile_options(credential_resource_composition_tests PRIVATE /utf-8)
        endif()
        add_test(NAME credential_resource_composition COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:credential_resource_composition_tests>)
        add_executable(fictional_resource_slot_tests tests/FictionalResourceSlotTests.cpp tests/FictionalResourceSlot.h)
        target_link_libraries(fictional_resource_slot_tests PRIVATE Qt6::Core)
        if(MSVC)
            target_compile_options(fictional_resource_slot_tests PRIVATE /utf-8)
        endif()
        add_test(NAME fictional_resource_slot COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:fictional_resource_slot_tests>)
        add_executable(owned_fictional_file_tests tests/OwnedFictionalFileTests.cpp tests/OwnedFictionalFile.h)
        target_link_libraries(owned_fictional_file_tests PRIVATE Qt6::Core)
        if(MSVC)
            target_compile_options(owned_fictional_file_tests PRIVATE /utf-8)
        endif()
        add_test(NAME owned_fictional_file COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:owned_fictional_file_tests>)
        add_executable(windows_file_handle_tests tests/WindowsFileHandleTests.cpp)
        target_link_libraries(windows_file_handle_tests PRIVATE Qt6::Core)
        if(MSVC)
            target_compile_options(windows_file_handle_tests PRIVATE /utf-8)
        endif()
        add_test(NAME windows_file_handle COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:windows_file_handle_tests>)
    endif()
    add_executable(credential_lease_manager_tests tests/CredentialLeaseManagerTests.cpp)
    target_link_libraries(credential_lease_manager_tests PRIVATE credential_lease_manager)
    if(MSVC)
        target_compile_options(credential_lease_manager_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME credential_lease_manager COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:credential_lease_manager_tests>)
    else()
        add_test(NAME credential_lease_manager COMMAND credential_lease_manager_tests)
    endif()
    add_executable(credential_lease_tests tests/CredentialLeaseTests.cpp)
    target_link_libraries(credential_lease_tests PRIVATE credential_lease)
    if(MSVC)
        target_compile_options(credential_lease_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME credential_lease COMMAND "${CMAKE_COMMAND}" -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" $<TARGET_FILE:credential_lease_tests>)
    else()
        add_test(NAME credential_lease COMMAND credential_lease_tests)
    endif()
    # Keep the fake yt-dlp and its driver away from the production executable.
    if(WIN32)
        add_executable(controlled_ytdlp tests/ControlledYtDlp.cpp)
        target_link_libraries(controlled_ytdlp PRIVATE Qt6::Core)
        set_target_properties(controlled_ytdlp PROPERTIES
            OUTPUT_NAME "yt-dlp"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/controlled-process")
        add_executable(single_download_process_tests tests/SingleDownloadProcessTests.cpp)
        target_link_libraries(single_download_process_tests PRIVATE single_download_execution)
        set_target_properties(single_download_process_tests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/controlled-process")
        add_dependencies(single_download_process_tests controlled_ytdlp)
        if(MSVC)
            target_compile_options(controlled_ytdlp PRIVATE /utf-8)
            target_compile_options(single_download_process_tests PRIVATE /utf-8)
        endif()
        add_test(NAME single_download_process
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:single_download_process_tests>)
        set_tests_properties(single_download_process PROPERTIES TIMEOUT 45)
        add_executable(public_playlist_preview WIN32 tests/PublicPlaylistPreview.cpp)
        target_link_libraries(public_playlist_preview PRIVATE download_signal_bridge Qt6::Widgets)
        if(MSVC)
            target_compile_options(public_playlist_preview PRIVATE /utf-8)
        endif()
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            add_test(NAME public_playlist_preview_offline COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" QT_QPA_PLATFORM=offscreen
                $<TARGET_FILE:public_playlist_preview> --self-test)
            set_tests_properties(public_playlist_preview_offline PROPERTIES TIMEOUT 20)
        endif()
        # Explicit local opt-in only: do not auto-discover or launch a user's yt-dlp.
        add_executable(standalone_playlist_engine_probe EXCLUDE_FROM_ALL tests/StandalonePlaylistEngineProbe.cpp)
        target_link_libraries(standalone_playlist_engine_probe PRIVATE download_signal_bridge)
        if(MSVC)
            target_compile_options(standalone_playlist_engine_probe PRIVATE /utf-8)
        endif()
    endif()

    add_executable(single_download_execution_tests tests/SingleDownloadExecutionTests.cpp)
    target_link_libraries(single_download_execution_tests PRIVATE single_download_execution)
    if(MSVC)
        target_compile_options(single_download_execution_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME single_download_execution
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:single_download_execution_tests>)
    else()
        add_test(NAME single_download_execution COMMAND single_download_execution_tests)
    endif()

    add_executable(download_signal_bridge_tests tests/DownloadSignalBridgeTests.cpp)
    target_link_libraries(download_signal_bridge_tests PRIVATE download_signal_bridge)
    if(MSVC)
        target_compile_options(download_signal_bridge_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME download_signal_bridge
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:download_signal_bridge_tests>)
    else()
        add_test(NAME download_signal_bridge COMMAND download_signal_bridge_tests)
    endif()

    add_executable(download_event_router_tests tests/DownloadEventRouterTests.cpp)
    target_link_libraries(download_event_router_tests PRIVATE download_event_router)
    if(MSVC)
        target_compile_options(download_event_router_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME download_event_router
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:download_event_router_tests>)
    else()
        add_test(NAME download_event_router COMMAND download_event_router_tests)
    endif()

    add_executable(automatic_format_sort_tests tests/AutomaticFormatSortTests.cpp)
    target_link_libraries(automatic_format_sort_tests PRIVATE Qt6::Core)
    if(MSVC)
        target_compile_options(automatic_format_sort_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME automatic_format_sort
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:automatic_format_sort_tests>)
    else()
        add_test(NAME automatic_format_sort COMMAND automatic_format_sort_tests)
    endif()

    add_executable(download_request_mapper_tests tests/DownloadRequestMapperTests.cpp)
    target_link_libraries(download_request_mapper_tests PRIVATE download_request_mapper)
    if(MSVC)
        target_compile_options(download_request_mapper_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME download_request_mapper
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:download_request_mapper_tests>
        )
    else()
        add_test(NAME download_request_mapper COMMAND download_request_mapper_tests)
    endif()

    add_executable(serial_download_session_tests tests/SerialDownloadSessionTests.cpp)
    target_link_libraries(serial_download_session_tests PRIVATE serial_download_session)
    if(MSVC)
        target_compile_options(serial_download_session_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME serial_download_session
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:serial_download_session_tests>
        )
    else()
        add_test(NAME serial_download_session COMMAND serial_download_session_tests)
    endif()

    add_executable(download_request_tests tests/DownloadRequestTests.cpp)
    target_link_libraries(download_request_tests PRIVATE download_request)
    if(MSVC)
        target_compile_options(download_request_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME download_request
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:download_request_tests>
        )
    else()
        add_test(NAME download_request COMMAND download_request_tests)
    endif()

    add_executable(session_item_lifecycle_tests
        tests/SessionItemLifecycleTests.cpp
    )
    target_link_libraries(session_item_lifecycle_tests PRIVATE session_item_lifecycle)
    if(MSVC)
        target_compile_options(session_item_lifecycle_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME session_item_lifecycle
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:session_item_lifecycle_tests>
        )
    else()
        add_test(NAME session_item_lifecycle COMMAND session_item_lifecycle_tests)
    endif()

    add_executable(format_selection_policy_tests
        tests/FormatSelectionPolicyTests.cpp
    )
    target_link_libraries(format_selection_policy_tests PRIVATE format_selection_policy)
    if(MSVC)
        target_compile_options(format_selection_policy_tests PRIVATE /utf-8)
    endif()
    if(WIN32)
        add_test(NAME format_selection_policy
            COMMAND "${CMAKE_COMMAND}" -E env
                "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}"
                $<TARGET_FILE:format_selection_policy_tests>
        )
    else()
        add_test(NAME format_selection_policy COMMAND format_selection_policy_tests)
    endif()
endif()

# ============================================================
# 主程序：YtdlpGuiRelease_2.0
# ============================================================

qt_add_executable(YtdlpGuiRelease_2.0
    WIN32

    # --------------------------------------------------------
    # 主窗口
    # --------------------------------------------------------

    YtdlpGuiRelease_2.0.cpp
    YtdlpGuiRelease_2.0.h

    # --------------------------------------------------------
    # yt-dlp 视频解析引擎
    # --------------------------------------------------------

    core/YtDlpEngine.cpp
    core/YtDlpEngine.h

    # --------------------------------------------------------
    # V0.5.2 新增：yt-dlp 视频下载引擎
    # --------------------------------------------------------

    core/YtDlpDownloadEngine.cpp
    core/YtDlpDownloadEngine.h
)

# ============================================================
# Qt 模块链接
# ============================================================

target_link_libraries(YtdlpGuiRelease_2.0
    PRIVATE
    Qt6::Widgets
    format_selection_policy
    download_request_mapper
)

# ============================================================
# Exercise the actual main window with an alternate, offline-only test driver.
if(WIN32 AND BUILD_TESTING AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_executable(offline_playlist_home_tests tests/OfflinePlaylistHomeTests.cpp
        YtdlpGuiRelease_2.0.cpp YtdlpGuiRelease_2.0.h
        core/YtDlpEngine.cpp core/YtDlpEngine.h
        core/YtDlpDownloadEngine.cpp core/YtDlpDownloadEngine.h)
    target_compile_definitions(offline_playlist_home_tests PRIVATE R08_HOME_EXPANSION_TEST_DRIVER APP_VERSION="${PROJECT_VERSION}")
    target_link_libraries(offline_playlist_home_tests PRIVATE Qt6::Widgets format_selection_policy download_request_mapper crypt32)
    add_dependencies(offline_playlist_home_tests r08_offline_expansion_fixture controlled_ytdlp)
    if(MSVC)
        target_compile_options(offline_playlist_home_tests PRIVATE /utf-8)
    endif()
    add_test(NAME offline_playlist_home COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture>)
    add_test(NAME public_playlist_home_metadata COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --public)
    add_test(NAME offline_playlist_candidates COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --candidates)
    set_tests_properties(offline_playlist_home public_playlist_home_metadata offline_playlist_candidates PROPERTIES TIMEOUT 20 SKIP_RETURN_CODE 77)
    add_test(NAME offline_playlist_candidate_download COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --candidate-download)
    set_tests_properties(offline_playlist_candidate_download PROPERTIES TIMEOUT 35 SKIP_RETURN_CODE 77)
    add_test(NAME public_bilibili_candidate_download COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --public-selected)
    set_tests_properties(public_bilibili_candidate_download PROPERTIES TIMEOUT 30 SKIP_RETURN_CODE 77)
    add_test(NAME regular_home_candidate_trial COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --regular-candidates)
    set_tests_properties(regular_home_candidate_trial PROPERTIES TIMEOUT 25 SKIP_RETURN_CODE 77)
    add_test(NAME regular_home_public_candidate_trial COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen"
        "R08_CANDIDATE_COEXISTENCE=1"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --regular-public)
    set_tests_properties(regular_home_public_candidate_trial PROPERTIES TIMEOUT 25 SKIP_RETURN_CODE 77)
    add_test(NAME normal_home_public_candidate COMMAND "${CMAKE_COMMAND}" -E env
        "PATH=$<TARGET_FILE_DIR:Qt6::Core>;$ENV{PATH}" "QT_QPA_PLATFORM=offscreen" "R08_CANDIDATE_COEXISTENCE=1"
        $<TARGET_FILE:offline_playlist_home_tests> $<TARGET_FILE:r08_offline_expansion_fixture> --normal-public)
    # This UI scenario covers multiple serial fixtures, including optional same-size screenshot captures.
    set_tests_properties(normal_home_public_candidate PROPERTIES TIMEOUT 45 SKIP_RETURN_CODE 77)
    set_tests_properties(offline_playlist_candidate_download public_bilibili_candidate_download regular_home_candidate_trial regular_home_public_candidate_trial normal_home_public_candidate PROPERTIES
        ENVIRONMENT "R08_CTEST_OUTPUT=${CMAKE_CURRENT_SOURCE_DIR}/out/r08-test-output/automated")
endif()

# ============================================================
# Windows DPAPI
#
# 用于加密保存 Cookie（CryptProtectData / CryptUnprotectData）。
# ============================================================

if(WIN32)
    target_link_libraries(YtdlpGuiRelease_2.0
        PRIVATE
        crypt32
    )
endif()

# ============================================================
# 程序版本宏
#
# 供 main() 中的
# app.setApplicationVersion(APP_VERSION)
# 使用。
# ============================================================

target_compile_definitions(YtdlpGuiRelease_2.0
    PRIVATE
    APP_VERSION="0.6.3"
)
option(R08_RELEASE_CANDIDATE "Build an isolated R08 verification candidate" OFF)
if(R08_RELEASE_CANDIDATE)
    if(NOT WIN32 OR NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
        message(FATAL_ERROR "R08 candidate requires Windows x64 Release")
    endif()
    if(NOT CMAKE_BINARY_DIR STREQUAL "${CMAKE_SOURCE_DIR}/out/build/r08-candidate")
        message(FATAL_ERROR "R08 candidate requires its dedicated out/build/r08-candidate directory")
    endif()
    target_compile_definitions(YtdlpGuiRelease_2.0 PRIVATE R08_RELEASE_CANDIDATE)
endif()
if(WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(r08_home_output "${CMAKE_CURRENT_SOURCE_DIR}/out/r08-test-output/normal-home-candidates")
    file(MAKE_DIRECTORY "${r08_home_output}")
    target_compile_definitions(YtdlpGuiRelease_2.0 PRIVATE R08_HOME_OUTPUT_ROOT="${r08_home_output}")
endif()

# ============================================================
# 字符集设置
# ============================================================

if(MSVC)

    target_compile_options(YtdlpGuiRelease_2.0
        PRIVATE
        /utf-8
    )

endif()


# ============================================================
# CMake 配置输出
# ============================================================

message(STATUS "======================================")
message(STATUS "Project: YtdlpGuiRelease_2.0")
message(STATUS "Project Version: ${PROJECT_VERSION}")
message(STATUS "Qt Version: ${Qt6_VERSION}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")

message(STATUS "Font: Noto Sans SC")
message(STATUS "Font License: SIL OFL 1.1")

message(STATUS "Main Target: YtdlpGuiRelease_2.0")
message(STATUS "Parser Engine: YtDlpEngine")
message(STATUS "Download Engine: YtDlpDownloadEngine")

message(STATUS "======================================")