# cmake -DSOURCE=<file> -DDESTINATION=<file> -P CopyIfExists.cmake
# Copies an optional build input when it exists and differs. A missing one is not an error for the
# build, but it is printed so that a release without its companion app is noticed here.
if(EXISTS "${SOURCE}")
    file(COPY_FILE "${SOURCE}" "${DESTINATION}" ONLY_IF_DIFFERENT)
else()
    message("CopyIfExists: ${SOURCE} is not there, so nothing is placed at ${DESTINATION}")
endif()
