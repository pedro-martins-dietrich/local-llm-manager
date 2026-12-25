cmake_minimum_required(VERSION 3.24)
project(LocalLLMManager VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


find_package(glfw3 CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(nfd CONFIG REQUIRED)
find_package(CURL CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)


file(GLOB_RECURSE SRC_FILES CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "src/*.cpp")
list(FILTER SRC_FILES EXCLUDE REGEX "^src/platform/tray/")
add_executable(LocalLLMManager ${SRC_FILES})

target_include_directories(LocalLLMManager PRIVATE src)
target_link_libraries(LocalLLMManager PRIVATE imgui::imgui glfw nfd::nfd CURL::libcurl OpenGL::GL Threads::Threads)

if(WIN32)
    set_target_properties(LocalLLMManager PROPERTIES WIN32_EXECUTABLE TRUE)

    target_link_libraries(LocalLLMManager PRIVATE dxgi shell32 ole32 pdh dwmapi)

    enable_language(RC)
    target_sources(LocalLLMManager PRIVATE resources/app.rc)
endif()

if(APPLE)
    enable_language(OBJCXX)
    target_sources(LocalLLMManager PRIVATE src/platform/metal.mm)
    target_link_libraries(LocalLLMManager PRIVATE "-framework Metal" "-framework Foundation")
    set_target_properties(LocalLLMManager PROPERTIES MACOSX_BUNDLE TRUE)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(command_test tests/command_test.cpp src/server/command.cpp src/config/config.cpp)
    target_include_directories(command_test PRIVATE src)
    if(WIN32)
        target_link_libraries(command_test PRIVATE shell32 ole32)
    endif()
    add_test(NAME command_generation COMMAND command_test)

    add_executable(service_monitor_test tests/service_monitor_test.cpp src/services/service_monitor.cpp)
    target_include_directories(service_monitor_test PRIVATE src)
    target_link_libraries(service_monitor_test PRIVATE CURL::libcurl Threads::Threads)
    add_test(NAME service_monitor COMMAND service_monitor_test)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/src/platform/tray/tray.cmake")

include(GNUInstallDirs)
install(TARGETS LocalLLMManager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} BUNDLE DESTINATION .)

set(CPACK_PACKAGE_NAME "LocalLLMManager")
set(CPACK_PACKAGE_VENDOR "LocalLLMManager")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")

set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Local language model server manager")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Local LLM Manager")
set(CPACK_PACKAGE_EXECUTABLES "LocalLLMManager" "Local LLM Manager")

set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")

if(WIN32)
	set(CPACK_GENERATOR "ZIP;NSIS")
	set(CPACK_NSIS_DISPLAY_NAME "Local LLM Manager")
	set(CPACK_NSIS_PACKAGE_NAME "Local LLM Manager")
	set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico")
	set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.ico")
	set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\LocalLLMManager.exe")
	set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
	set(CPACK_CREATE_DESKTOP_LINKS "LocalLLMManager")
elseif(APPLE)
	set(CPACK_GENERATOR "ZIP;DragNDrop")
else()
	set(CPACK_GENERATOR "TGZ;DEB")
	set(CPACK_DEBIAN_PACKAGE_MAINTAINER "LocalLLMManager")
	set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
endif()

include(CPack)
