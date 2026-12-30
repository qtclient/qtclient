# qtclient — config for Mods built with or against this build.
#
# Mods see only include/qtclient/abi (qtclient_add_mod): desktop Mods are runtime
# MODULEs (mods/<id>/native/mod.*, loaded by ModLoader); wasm Mods are STATIC_ABI
# archives linked into tibia.wasm (the wasm Qt kit is static). QtClient::ModAbi is the
# abi include root; nothing links against tibia's own symbols.

include_guard(GLOBAL)

function(qtclient_mod_abi_finalize)
  if(NOT TARGET tibia)
    message(FATAL_ERROR "qtclient_mod_abi_finalize: tibia target missing")
  endif()

  if(NOT TARGET qtclient_mod_abi)
    add_library(qtclient_mod_abi INTERFACE)
    target_include_directories(qtclient_mod_abi INTERFACE
      "$<BUILD_INTERFACE:${TIBIA_ROOT}/include>"
      "$<INSTALL_INTERFACE:include>")
  endif()

  if(NOT TARGET QtClient::ModAbi)
    add_library(QtClient::ModAbi ALIAS qtclient_mod_abi)
  endif()

  set(_qtclient_config_dir "${CMAKE_BINARY_DIR}/cmake")
  file(MAKE_DIRECTORY "${_qtclient_config_dir}")
  file(WRITE "${_qtclient_config_dir}/QtClientConfig.cmake" "# Generated — build tree (abi include root; Mods never link tibia)
if(NOT TARGET QtClient::ModAbi)
  add_library(QtClient::ModAbi INTERFACE IMPORTED)
  set_target_properties(QtClient::ModAbi PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES \"${TIBIA_ROOT}/include\")
endif()
set(QtClient_FOUND TRUE)
set(QTCLIENT_ROOT \"${TIBIA_ROOT}\")
")
  message(STATUS "qtclient_mod_abi: Mods via abi/ (desktop MODULE, wasm STATIC_ABI; no ENABLE_EXPORTS)")
endfunction()
