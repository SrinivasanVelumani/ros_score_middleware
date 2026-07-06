cmake_minimum_required(VERSION 3.16)
project(image_bridge)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── ROS 2 dependencies ────────────────────────────────────────────────────────
find_package(ament_cmake REQUIRED)
find_package(rclcpp      REQUIRED)
find_package(sensor_msgs REQUIRED)

# ── Paths to the Bazel-built bridge library ───────────────────────────────────
# Before running colcon build, first build the shared library from middleware/:
#   bazel build //src:libimage_ipc_bridge.so
#
# Use realpath to resolve the canonical middleware dir regardless of whether
# colcon discovered this package through a bazel symlink (bazel-middleware/).
execute_process(
    COMMAND realpath "${CMAKE_CURRENT_SOURCE_DIR}/.."
    OUTPUT_VARIABLE MIDDLEWARE_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

include_directories("${MIDDLEWARE_DIR}/src")  # image_ipc_bridge.h

set(IMAGE_IPC_BRIDGE_LIB "${MIDDLEWARE_DIR}/bazel-bin/src/libimage_ipc_bridge.so")
if(NOT EXISTS "${IMAGE_IPC_BRIDGE_LIB}")
    message(FATAL_ERROR
        "IPC bridge library not found at:\n  ${IMAGE_IPC_BRIDGE_LIB}\n"
        "Build it first (from middleware/):\n"
        "  bazel build //src:libimage_ipc_bridge.so")
endif()
message(STATUS "image_bridge: found IPC bridge lib at ${IMAGE_IPC_BRIDGE_LIB}")

# ── Bridge node executable ────────────────────────────────────────────────────
add_executable(image_bridge_node src/image_bridge_node.cpp)

target_link_libraries(image_bridge_node
    ${IMAGE_IPC_BRIDGE_LIB}
)

ament_target_dependencies(image_bridge_node
    rclcpp
    sensor_msgs
)

# ── Install ───────────────────────────────────────────────────────────────────
install(TARGETS image_bridge_node
    DESTINATION lib/${PROJECT_NAME}
)

# Install the shared library alongside the node so it is found at runtime
install(FILES ${IMAGE_IPC_BRIDGE_LIB}
    DESTINATION lib
)

ament_package()
