# Launcher classes (launcher/src) that are self-contained enough to test.
set(_launcher_src ${CMAKE_SOURCE_DIR}/launcher/src)
find_package(Qt6 REQUIRED COMPONENTS Core Network)

add_executable(launcher_package_tests
    package_test.cpp
    ${_launcher_src}/package.cpp ${_launcher_src}/package.h
    ${_launcher_src}/cloudflarecdntrace.cpp ${_launcher_src}/cloudflarecdntrace.h)
set_target_properties(launcher_package_tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON AUTOMOC ON)
target_include_directories(launcher_package_tests PRIVATE ${_launcher_src} ${CMAKE_SOURCE_DIR}/shared/src)
target_link_libraries(launcher_package_tests PRIVATE GTest::gtest GTest::gtest_main Qt6::Core Qt6::Network qtclient_shared)
gtest_discover_tests(launcher_package_tests)

# Installs packages from a file:// CDN into a temporary home.
find_package(Qt6 REQUIRED COMPONENTS Concurrent)
add_executable(launcher_installation_tests
    installation_test.cpp
    ${_launcher_src}/brand.cpp ${_launcher_src}/brand.h
    ${_launcher_src}/installationmanager.cpp ${_launcher_src}/installationmanager.h
    ${_launcher_src}/launcherconfigurationhandler.cpp ${_launcher_src}/launcherconfigurationhandler.h
    ${_launcher_src}/launcherfilesystemhelper.cpp ${_launcher_src}/launcherfilesystemhelper.h
    ${_launcher_src}/package.cpp ${_launcher_src}/package.h
    ${_launcher_src}/packagefiledownloader.cpp ${_launcher_src}/packagefiledownloader.h
    ${_launcher_src}/packageinstallation.cpp ${_launcher_src}/packageinstallation.h
    ${_launcher_src}/unpack.cpp)
set_target_properties(launcher_installation_tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON AUTOMOC ON)
target_compile_definitions(launcher_installation_tests PRIVATE
    TIBIA_PRODUCT_NAME="LauncherTest" TIBIA_PRODUCT_ORG="qtclient" TIBIA_PRODUCT_BUNDLE_ID="qtclient.launchertest"
    TIBIA_PRODUCT_URL="" TIBIA_DEFAULT_CDN="")
target_include_directories(launcher_installation_tests PRIVATE
    ${_launcher_src} ${CMAKE_SOURCE_DIR}/shared/src ${CMAKE_SOURCE_DIR}/shared/src/lzma)
target_link_libraries(launcher_installation_tests PRIVATE
    GTest::gtest Qt6::Core Qt6::Network Qt6::Concurrent qtclient_shared)
gtest_discover_tests(launcher_installation_tests)

find_package(Qt6 REQUIRED COMPONENTS Gui)
add_executable(launcher_systemsurvey_tests
    systemsurvey_test.cpp
    ${_launcher_src}/systemsurvey/systemsurveycreator.cpp
    ${_launcher_src}/systemsurvey/systemsurveytojsonconverter.cpp)
set_target_properties(launcher_systemsurvey_tests PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
target_include_directories(launcher_systemsurvey_tests PRIVATE ${_launcher_src}/systemsurvey ${CMAKE_SOURCE_DIR}/shared/src)
target_link_libraries(launcher_systemsurvey_tests PRIVATE GTest::gtest GTest::gtest_main Qt6::Core Qt6::Gui Qt6::Network qtclient_shared)
if(APPLE)
  target_link_libraries(launcher_systemsurvey_tests PRIVATE "-framework ApplicationServices")
endif()
gtest_discover_tests(launcher_systemsurvey_tests)
