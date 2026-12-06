# Removes the files listed in install_manifest.txt, which `cmake --install`
# writes into the build folder. Run through the uninstall target.
if(NOT EXISTS install_manifest.txt)
    message(FATAL_ERROR "Nothing to uninstall: install_manifest.txt is missing. Was it installed from this build folder?")
endif()

file(STRINGS install_manifest.txt files)
foreach(file IN LISTS files)
    if(EXISTS "${file}" OR IS_SYMLINK "${file}")
        message(STATUS "Removing ${file}")
        file(REMOVE "${file}")
    endif()
endforeach()
