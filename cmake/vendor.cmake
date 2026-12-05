
function(vendor_header URL DEST SHA256)
    if(NOT EXISTS "${DEST}")
        file(DOWNLOAD "${URL}" "${DEST}" EXPECTED_HASH SHA256=${SHA256} SHOW_PROGRESS)
    endif()
endfunction()

set(LIBRETRO_DIR "${CMAKE_SOURCE_DIR}/vendor/libretro")
vendor_header(
    "https://raw.githubusercontent.com/libretro/RetroArch/ee3eae34c425a1645b923395854dda7f2543df3/libretro-common/include/libretro.h"
    "${LIBRETRO_DIR}/libretro.h"
    64812c79b2a8d91db08e0277978d6c8716446749401a2572b28c876bfd9487b8)

set(CGLTF_DIR "${CMAKE_SOURCE_DIR}/vendor/cgltf")
vendor_header(
    "https://raw.githubusercontent.com/jkuhlmann/cgltf/v1.14/cgltf.h"
    "${CGLTF_DIR}/cgltf.h"
    19db3bdf85f6aa991a3b9d056641bcb39a2ef11cd5211e7a9f6b6c307d9ebc64)

set(STB_DIR "${CMAKE_SOURCE_DIR}/vendor/stb")
vendor_header(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_image.h"
    "${STB_DIR}/stb_image.h"
    dfc2aadda6295f67f677587773f25e5bf8c8ad427ed0db7c518525c91e72e020)
