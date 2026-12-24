# CIP shared:: — classes CipSoft compiles into both the client and the launcher.
# One class per file pair under src/, namespace tibia::shared.

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)
find_package(ZLIB REQUIRED)
# CipSoft's process log (shared::setUpLogging) is spdlog.
find_package(spdlog CONFIG REQUIRED)

add_library(qtclient_shared STATIC
  src/clipboardhelper.cpp
  src/clipboardhelper.h
  src/clockservice.cpp
  src/clockservice.h
  src/colorhelper.cpp
  src/colorhelper.h
  src/coordinate.h
  src/crashhandler.cpp
  src/crashhandler.h
  src/crashreportdata.cpp
  src/crashreportdata.h
  src/crashreportsender.cpp
  src/crashreportsender.h
  src/datetimehelper.cpp
  src/datetimehelper.h
  src/downloadpool.cpp
  src/producttext.cpp
  src/producttext.h
  src/randomhints.cpp
  src/randomhints.h
  src/downloadpool.h
  src/executor.cpp
  src/executor.h
  src/extent.h
  src/highlighttimer.cpp
  src/highlighttimer.h
  src/iclockservice.h
  src/imagehistogram.cpp
  src/imagehistogram.h
  src/jsondocumenthttppostsender.cpp
  src/jsondocumenthttppostsender.h
  src/jsondocumentuploaderbase.cpp
  src/jsondocumentuploaderbase.h
  src/jsonhelper.cpp
  src/jsonhelper.h
  src/jsonvalidator.cpp
  src/jsonvalidator.h
  src/launcherutils.cpp
  src/launcherutils.h
  src/networkaccessmanagerauthenticationhandler.cpp
  src/networkaccessmanagerauthenticationhandler.h
  src/paginationproxymodel.cpp
  src/paginationproxymodel.h
  src/qnetworkaccessmanagerwrapper.cpp
  src/qnetworkaccessmanagerwrapper.h
  src/qnetworkreplywrapper.cpp
  src/qnetworkreplywrapper.h
  src/qtconnectionmanager.cpp
  src/qtconnectionmanager.h
  src/qtconnectionwrapper.cpp
  src/qtconnectionwrapper.h
  src/ringbufferstopwatch.cpp
  src/ringbufferstopwatch.h
  src/rpcserviceclient.cpp
  src/rpcserviceclient.h
  src/rpcserviceconnection.cpp
  src/rpcserviceconnection.h
  src/rpcserviceerror.cpp
  src/rpcserviceerror.h
  src/rpcserviceserver.cpp
  src/rpcserviceserver.h
  src/singlethreadedlowpriorityexecutor.cpp
  src/singlethreadedlowpriorityexecutor.h
  src/synchronousexecutor.cpp
  src/synchronousexecutor.h
  src/textbrowserwithnetwork.cpp
  src/textbrowserwithnetwork.h
  src/bundle.cpp
  src/bundle.h
  src/compressionhelper.cpp
  src/compressionhelper.h
  src/decompressionerror.cpp
  src/decompressionerror.h
  src/filesystemhelper.cpp
  src/filesystemhelper.h
  src/hashhelper.cpp
  src/hashhelper.h
  src/localfileinfo.cpp
  src/localfileinfo.h
  src/logging.cpp
  src/logging.h
  src/lzmacompressedreadonlymemoryblob.cpp
  src/lzmacompressedreadonlymemoryblob.h
  src/randomnumbergenerator.cpp
  src/randomnumbergenerator.h
  src/readonlymemoryblob.cpp
  src/readonlymemoryblob.h
  src/rsahelper.cpp
  src/rsahelper.h
  src/xteahelper.cpp
  src/xteahelper.h
  src/zlibbasewrapper.cpp
  src/zlibbasewrapper.h
  src/zlibdeflatewrapper.cpp
  src/zlibdeflatewrapper.h
  src/zlibinflatewrapper.cpp
  src/zlibinflatewrapper.h
  # LZMA SDK decoder (the bundle library's LZMA codec).
  src/lzma/LzmaDec.c
  src/timelapseclockservice.cpp
  src/timelapseclockservice.h
  src/systemsurvey/systemsurvey.h
  src/systemsurvey/systemsurveyvalueretriever.cpp
  src/systemsurvey/systemsurveyvalueretriever.h
)
set_target_properties(qtclient_shared PROPERTIES AUTOMOC ON CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(qtclient_shared PRIVATE QT_NO_KEYWORDS)
target_include_directories(qtclient_shared PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(qtclient_shared PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/src/lzma")
target_link_libraries(qtclient_shared PUBLIC Qt6::Widgets Qt6::Network ZLIB::ZLIB)
target_link_libraries(qtclient_shared PRIVATE spdlog::spdlog)
if(APPLE AND NOT IOS AND NOT EMSCRIPTEN)
  # systemsurvey::TSystemSurveyValueRetriever: screen modes (CoreGraphics).
  target_link_libraries(qtclient_shared PUBLIC "-framework ApplicationServices")
endif()

# CipSoft links Google Breakpad for TCrashHandler's minidumps (vcpkg `breakpad`,
# desktop only). WASM and mobile builds have no handler.
set(_qtclient_breakpad_platform OFF)
if((APPLE AND NOT IOS) OR WIN32 OR (UNIX AND NOT APPLE AND NOT ANDROID))
  if(NOT EMSCRIPTEN)
    set(_qtclient_breakpad_platform ON)
  endif()
endif()
if(_qtclient_breakpad_platform)
  find_package(unofficial-breakpad CONFIG QUIET)
  if(TARGET unofficial::breakpad::libbreakpad_client)
    target_link_libraries(qtclient_shared PRIVATE unofficial::breakpad::libbreakpad_client)
    target_compile_definitions(qtclient_shared PRIVATE QTCLIENT_HAVE_BREAKPAD=1)
  elseif(DEFINED VCPKG_TOOLCHAIN)
    message(FATAL_ERROR "qtclient_shared: vcpkg breakpad missing (apps/qtclient/vcpkg.json)")
  else()
    message(STATUS "qtclient_shared: no Breakpad outside vcpkg; TCrashHandler installs no handler")
  endif()
endif()
