# Stage a small, pinned Node profile without editing the Cocos checkout. Only
# this player omits the private JS memory view and the 3D Scene RTTI dependency.
find_program(CQJ_PATCH patch REQUIRED)
set(sources ${cocos_native}/cocos)
set(staging ${CMAKE_CURRENT_BINARY_DIR}/staging)
set(profile ${CMAKE_CURRENT_BINARY_DIR}/include)
set(patched core/scene-graph/Node.h core/scene-graph/Node.cpp math/Vec3.cpp)
foreach(file IN LISTS patched)
    configure_file("${sources}/${file}" "${staging}/${file}" COPYONLY)
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS node.patch)
execute_process(COMMAND "${CQJ_PATCH}" -s -p1 -i "${CMAKE_CURRENT_SOURCE_DIR}/node.patch"
    WORKING_DIRECTORY "${staging}" COMMAND_ERROR_IS_FATAL ANY)
foreach(file IN LISTS patched)
    configure_file("${staging}/${file}" "${profile}/${file}" COPYONLY)
endforeach()
target_include_directories(cqj_player BEFORE PUBLIC "${profile}")
target_sources(cqj_player PRIVATE
    ${profile}/core/scene-graph/Node.cpp ${profile}/math/Vec3.cpp
    ${sources}/core/data/Object.cpp ${sources}/core/platform/Debug.cpp
    ${sources}/core/utils/IDGenerator.cpp ${sources}/base/RefCounted.cpp
    ${sources}/base/Log.cpp ${sources}/math/Mat3.cpp ${sources}/math/Mat4.cpp
    ${sources}/math/MathUtil.cpp ${sources}/math/Quaternion.cpp ${sources}/math/Utils.cpp
    ${sources}/math/Vec4.cpp)
if(ANDROID)
    target_include_directories(cqj_player PRIVATE "${ANDROID_NDK}/sources/android/cpufeatures")
    target_link_libraries(cqj_player PUBLIC log)
endif()
# Discard unused upstream Node methods, including services outside the 2D profile.
if(APPLE)
    target_link_options(cqj_player INTERFACE -Wl,-dead_strip)
else()
    target_link_options(cqj_player INTERFACE -Wl,--gc-sections)
endif()
