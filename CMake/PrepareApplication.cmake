# Gives a program that is linked to VishengineCore or VishengineEditor what it needs to run, in a folder that can be moved or shipped on
# its own: the compiled shaders, the assets, the fonts of the editor and the shared libraries (see Platform/Paths.h).
#
#   vishengine_prepare_application(<target>)
#
# The programs of a project are together in the folder of the build with its name.
function(vishengine_prepare_application target)
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${PROJECT_NAME})
    if(MSVC)
        target_link_options(${target} PRIVATE $<$<CONFIG:Debug>:/DEBUG:FASTLINK>)
    endif()
    get_target_property(hasIpo VishengineCore INTERPROCEDURAL_OPTIMIZATION_RELEASE)
    if(hasIpo)
        set_property(TARGET ${target} PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    endif()

    # One for all the programs of the project: two that copy to the same folder at the same time would disturb each other.
    # A custom target runs on every build, so editing a shader alone is enough to refresh the copy.
    set(resources ${PROJECT_NAME}Resources)
    if(NOT TARGET ${resources})
        get_target_property(engineBinaryDirectory VishengineCore BINARY_DIR)
        get_target_property(engineSourceDirectory VishengineCore SOURCE_DIR)
        set(fonts ${engineSourceDirectory}/Libs/imgui/misc/fonts)
        add_custom_target(${resources}
                COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                        ${engineBinaryDirectory}/Spirv
                        $<TARGET_FILE_DIR:${target}>/Spirv
                COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
                        ${VISHENGINE_RESOURCE_ROOT}/Assets
                        $<TARGET_FILE_DIR:${target}>/Assets
                # Editor fonts (Apache 2.0, shipped with Dear ImGui).
                COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:${target}>/Fonts
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        ${fonts}/Roboto-Medium.ttf
                        ${fonts}/Cousine-Regular.ttf
                        $<TARGET_FILE_DIR:${target}>/Fonts
                COMMENT "Copying the compiled shaders, assets and fonts of ${PROJECT_NAME}"
                VERBATIM
        )
        add_dependencies(${resources} VishengineShaders)
    endif()
    add_dependencies(${target} ${resources})

    # On Windows, shared dependencies (e.g. assimp) must sit next to the executable to be found at startup.
    if(WIN32)
        add_custom_command(TARGET ${target} POST_BUILD
                COMMAND "$<IF:$<BOOL:$<TARGET_RUNTIME_DLLS:${target}>>,${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${target}>;$<TARGET_FILE_DIR:${target}>,${CMAKE_COMMAND};-E;true>"
                COMMAND_EXPAND_LISTS
        )
    endif()
endfunction()
