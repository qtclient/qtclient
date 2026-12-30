# CipSoft's files. They are CipSoft's property and not in this repository: the build
# reads them from QTCLIENT_CIPSOFT_DIR, or from the gitignored <qtclient>/cipsoft/.
# Layout:
#   client/{qml,shaders,strings,conf,proto}/   files of CipSoft's client
#   client/{contract,protocol}/                its QML API and message list, as JSON
#   client/MANIFEST.json                       changes with every CipSoft release
#   launcher/{images,styles,documents}/        files of CipSoft's launcher
#   hints/, testdata/sessiondumps/             optional, used by some tests

if(NOT "$ENV{QTCLIENT_CIPSOFT_DIR}" STREQUAL "")
  # Cached: a regeneration started by ninja alone has no such environment.
  set(QTCLIENT_CIPSOFT_DIR "$ENV{QTCLIENT_CIPSOFT_DIR}" CACHE PATH "CipSoft files root" FORCE)
endif()
if(NOT "${QTCLIENT_CIPSOFT_DIR}" STREQUAL "")
  file(TO_CMAKE_PATH "${QTCLIENT_CIPSOFT_DIR}" _cipsoft_dir)
else()
  set(_cipsoft_dir "${CMAKE_CURRENT_LIST_DIR}/../cipsoft")
endif()
get_filename_component(_cipsoft_dir "${_cipsoft_dir}" ABSOLUTE)

foreach(_need client/qml/qmlcomponents client/contract/moc.json client/protocol/messages.json launcher/styles)
  if(NOT EXISTS "${_cipsoft_dir}/${_need}")
    message(FATAL_ERROR
      "CipSoft's files are missing: ${_cipsoft_dir}/${_need}\n"
      "They are not part of qtclient. Set QTCLIENT_CIPSOFT_DIR to a folder that has them "
      "(layout: cmake/CipSoftDir.cmake).")
  endif()
endforeach()

set(CIPSOFT_FILES_DIR "${_cipsoft_dir}" CACHE PATH "CipSoft files root" FORCE)
set(CIPSOFT_QML_DIR "${_cipsoft_dir}/client/qml" CACHE PATH "" FORCE)
set(CIPSOFT_SHADERS_DIR "${_cipsoft_dir}/client/shaders" CACHE PATH "" FORCE)
set(CIPSOFT_STRINGS_DIR "${_cipsoft_dir}/client/strings" CACHE PATH "" FORCE)
set(CIPSOFT_CONF_DIR "${_cipsoft_dir}/client/conf" CACHE PATH "" FORCE)
set(CIPSOFT_PROTO_DIR "${_cipsoft_dir}/client/proto" CACHE PATH "" FORCE)
message(STATUS "CipSoft files: ${CIPSOFT_FILES_DIR}")
