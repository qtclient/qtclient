# CIP's qmlcomponents module. The official client builds this with qt_add_qml_module
# (one qmlcache unit per file, qmldir generated at build time). upstream/ is vendored
# and has no CMake of its own; this function feeds that tree in.
#
# Prefer leaving CIP QML alone. Host has no client/overrides/ — pack
# overrides/ are the stock-path forks. Product UI that is not a stock-path fork
# belongs in client/mods/<pack>/qml or QTCLIENT_PACK qml/.
#
# Always stage QML into the build tree (qml-embed/) so qmlcachegen never emits
# …/qmlcomponents_../upstream paths that ninja cannot mkdir on Windows.
# Pack overrides/ are copied over the CIP stage before cachegen: qmlcache binds
# typed module components to the cached unit, so PackQmlInterceptor alone cannot
# replace MapWindowPane (etc.) on wasm/release. TIBIA_QML_DISK: NO_CACHEGEN +
# DiskQmlInterceptor hot-reloads pack overrides from disk.

function(_cip_write_if_changed path content)
  if(EXISTS "${path}")
    file(READ "${path}" current)
    if(current STREQUAL content)
      return()
    endif()
  endif()
  file(WRITE "${path}" "${content}")
endfunction()

function(cip_qml_module)
  # CipSoftDir.cmake (included from client/tibia/CMakeLists.txt) sets CIPSOFT_QML_DIR.
  set(root "${CIPSOFT_QML_DIR}/qmlcomponents")
  if(NOT EXISTS "${root}")
    message(FATAL_ERROR "cip qmlcomponents tree missing: ${root}")
  endif()
  if(EXISTS "${CIP_ROOT}/client/overrides")
    message(FATAL_ERROR
      "tibia: host client/overrides/ must not exist (CipSoft parity). "
      "Put stock forks in the pack overrides/ tree.")
  endif()

  if(TIBIA_QML_DISK)
    file(GLOB_RECURSE cip_files "${root}/*")
  else()
    file(GLOB_RECURSE cip_files CONFIGURE_DEPENDS "${root}/*")
  endif()

  set(qml_files)
  set(resources)
  set(singleton_lines)
  set(dir_entries)
  set(embed_root "${CMAKE_CURRENT_BINARY_DIR}/qml-embed/qmlcomponents")

  # Pack override roots (later entries win), same order as PackQmlInterceptor.
  set(_cip_override_roots)
  foreach(_mod IN LISTS QTCLIENT_ENABLED_MODS)
    if(EXISTS "${TIBIA_ROOT}/client/mods/${_mod}/overrides")
      list(APPEND _cip_override_roots "${TIBIA_ROOT}/client/mods/${_mod}/overrides")
    endif()
  endforeach()
  foreach(_prefix IN LISTS QTCLIENT_PACKS)
    if(NOT _prefix)
      continue()
    endif()
    # Windows prefixes arrive as D:\a\...; a backslash in a CONFIGURE_DEPENDS
    # glob breaks VerifyGlobs.cmake ("Invalid character escape").
    string(REPLACE "\\" "/" _prefix "${_prefix}")
    file(GLOB _pack_override_dirs "${_prefix}/mods/*/overrides")
    foreach(_odir IN LISTS _pack_override_dirs)
      list(APPEND _cip_override_roots "${_odir}")
    endforeach()
  endforeach()
  foreach(_dev IN LISTS QTCLIENT_DEV_PACK_SOURCES)
    string(REPLACE "\\" "/" _dev "${_dev}")
    if(_dev AND EXISTS "${_dev}/overrides")
      list(APPEND _cip_override_roots "${_dev}/overrides")
    endif()
  endforeach()
  if(_cip_override_roots)
    message(STATUS "cip qmlcomponents: baking pack overrides ← ${_cip_override_roots}")
    # Re-configure when a pack override changes (CIP glob alone would miss it).
    if(NOT TIBIA_QML_DISK)
      foreach(_oroot IN LISTS _cip_override_roots)
        file(GLOB_RECURSE _unused_override_watch CONFIGURE_DEPENDS
          "${_oroot}/qmlcomponents/*")
      endforeach()
    endif()
  endif()

  foreach(file IN LISTS cip_files)
    file(RELATIVE_PATH rel "${root}" "${file}")
    # Qt writes the module qmldir. Directory qmldirs are generated below so a
    # subdirectory import still sees its sibling types. CIP's vendored copies
    # are only a `prefer` line, which hides those siblings.
    if(rel MATCHES "(^|/)qmldir$")
      continue()
    endif()
    if(NOT rel MATCHES "\\.(qml|js)$")
      continue()
    endif()

    set(src "${file}")

    # Sources live under client/upstream, outside client/tibia. Qt's qmlcachegen
    # names cache dirs from the relative path → …/qmlcomponents_../upstream/…
    # which ninja cannot mkdir on Windows. Always stage into the build tree first.
    set(stub "${embed_root}/${rel}")
    get_filename_component(_stub_parent "${stub}" DIRECTORY)
    file(MAKE_DIRECTORY "${_stub_parent}")
    # Pack overrides/qmlcomponents/<rel> replace CIP before cachegen so the
    # typed module unit is the fork (runtime intercept cannot unbind qmlcache).
    # Only bake the wasm/WebGL stock forks that must ship inside qmlcomponents:
    # MapWindowPane (no Qt Blend / layer on wasm) and clientwindow (canvas mins,
    # no Glow warmup). Everything else stays CIP here and remaps from pack
    # disk at runtime — baking those pulled in idleot image URLs / `import idleot`
    # and broke createGameWindow.
    set(_override_src "")
    if(rel STREQUAL "qml/MapWindowPane.qml" OR rel STREQUAL "qml/clientwindow.qml")
      foreach(_oroot IN LISTS _cip_override_roots)
        set(_candidate "${_oroot}/qmlcomponents/${rel}")
        if(EXISTS "${_candidate}")
          set(_override_src "${_candidate}")
        endif()
      endforeach()
    endif()
    if(_override_src)
      configure_file("${_override_src}" "${stub}" COPYONLY)
      message(STATUS "cip qmlcomponents: bake ${rel}")
    else()
      configure_file("${src}" "${stub}" COPYONLY)
    endif()
    set(src "${stub}")

    set(singleton OFF)
    if(rel MATCHES "\\.qml$")
      file(READ "${src}" qml_text)
      if(qml_text MATCHES "(^|\n)pragma Singleton")
        set(singleton ON)
        if(rel MATCHES "^qml/[^/]+\\.qml$")
          get_filename_component(stem "${rel}" NAME_WE)
          list(APPEND singleton_lines "singleton ${stem} 1.0 ${stem}.qml")
        endif()
      endif()
    endif()
    if(singleton)
      set_source_files_properties("${src}" PROPERTIES
        QT_RESOURCE_ALIAS "${rel}"
        QT_QML_SINGLETON_TYPE TRUE)
    else()
      set_source_files_properties("${src}" PROPERTIES QT_RESOURCE_ALIAS "${rel}")
    endif()
    if(rel MATCHES "^qml/.+/.+\\.qml$")
      get_filename_component(dir "${rel}" DIRECTORY)
      get_filename_component(stem "${rel}" NAME_WE)
      if(singleton)
        list(APPEND dir_entries "${dir}|singleton ${stem} 1.0 ${stem}.qml")
      else()
        list(APPEND dir_entries "${dir}|${stem} 1.0 ${stem}.qml")
      endif()
    endif()
    list(APPEND qml_files "${src}")
  endforeach()

  # Base URL is qrc:/qt/qml/qmlcomponents/qml/. This directory qmldir keeps that
  # folder from becoming an implicit import of every sibling.
  set(inner_dir "${CMAKE_CURRENT_BINARY_DIR}/cip-qmldir/qml")
  file(MAKE_DIRECTORY "${inner_dir}")
  set(inner "${inner_dir}/qmldir")
  list(JOIN singleton_lines "\n" singleton_text)
  if(singleton_text)
    set(singleton_text "\n${singleton_text}")
  endif()
  _cip_write_if_changed("${inner}" "prefer :/qt/qml/qmlcomponents/qml/${singleton_text}\n")
  set_source_files_properties("${inner}" PROPERTIES QT_RESOURCE_ALIAS "qml/qmldir")
  list(APPEND resources "${inner}")

  set(dir_names)
  foreach(entry IN LISTS dir_entries)
    string(REGEX REPLACE "\\|.*$" "" dir "${entry}")
    list(APPEND dir_names "${dir}")
  endforeach()
  list(REMOVE_DUPLICATES dir_names)
  foreach(dir IN LISTS dir_names)
    set(lines)
    foreach(entry IN LISTS dir_entries)
      if(entry MATCHES "^${dir}\\|")
        string(REGEX REPLACE "^${dir}\\|" "" line "${entry}")
        list(APPEND lines "${line}")
      endif()
    endforeach()
    list(JOIN lines "\n" body)
    set(dir_qmldir "${CMAKE_CURRENT_BINARY_DIR}/cip-qmldir/${dir}/qmldir")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cip-qmldir/${dir}")
    _cip_write_if_changed("${dir_qmldir}" "${body}\n")
    set_source_files_properties("${dir_qmldir}" PROPERTIES QT_RESOURCE_ALIAS "${dir}/qmldir")
    list(APPEND resources "${dir_qmldir}")
  endforeach()

  set(_cip_qml_disk_args)
  if(TIBIA_QML_DISK)
    list(APPEND _cip_qml_disk_args NO_CACHEGEN)
  endif()

  qt_add_qml_module(qmlcomponents
    URI qmlcomponents
    VERSION 1.0
    STATIC
    NO_LINT
    ${_cip_qml_disk_args}
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/qmlcomponents"
    QML_FILES ${qml_files}
    RESOURCES ${resources}
    IMPORTS
      QtQuick
      QtQuick.Controls
      QtQuick.Controls.Basic
      QtQuick.Layouts
      QtQuick.Window
      QtQuick.Effects
      QtQuick.Dialogs
      QtQuick.Templates
      Qt5Compat.GraphicalEffects
  )
  target_link_libraries(qmlcomponents PUBLIC Qt6::Qml Qt6::Quick)
endfunction()
