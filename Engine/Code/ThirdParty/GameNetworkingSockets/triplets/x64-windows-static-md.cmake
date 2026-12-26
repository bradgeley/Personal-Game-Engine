# vcpkg's own triplet of this name, plus one setting: GameNetworkingSockets expects Protobuf as a DLL unless told otherwise,
# and then doesn't link
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
if(PORT STREQUAL "gamenetworkingsockets")
    set(VCPKG_CMAKE_CONFIGURE_OPTIONS "-DProtobuf_USE_STATIC_LIBS=ON")
endif()
