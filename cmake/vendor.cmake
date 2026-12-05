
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

set(MESHOPT_DIR "${CMAKE_SOURCE_DIR}/vendor/meshoptimizer")
set(MESHOPT_URL "https://raw.githubusercontent.com/zeux/meshoptimizer/v0.22")
vendor_header("${MESHOPT_URL}/src/meshoptimizer.h" "${MESHOPT_DIR}/meshoptimizer.h"
    47b02a8a87f5156a1fec891557e6e263e85087f774d80c0fd197c79d41d3b651)
vendor_header("${MESHOPT_URL}/src/allocator.cpp" "${MESHOPT_DIR}/allocator.cpp"
    73f4397c469353c71f9c8dc78d96418c5045502302f606403c464d6ac45804fe)
vendor_header("${MESHOPT_URL}/src/indexgenerator.cpp" "${MESHOPT_DIR}/indexgenerator.cpp"
    987b96315e14530be0809f7eda31c9e643b5aafa90619cc5acdc6721bccb2be3)
vendor_header("${MESHOPT_URL}/src/simplifier.cpp" "${MESHOPT_DIR}/simplifier.cpp"
    05c4cc3606e19f9da8bd40a507f8da33c3b63fa86abbdf6307441936af1b3d7c)
set(MESHOPT_SOURCES
    "${MESHOPT_DIR}/allocator.cpp"
    "${MESHOPT_DIR}/indexgenerator.cpp"
    "${MESHOPT_DIR}/simplifier.cpp")

vendor_header(
    "https://raw.githubusercontent.com/nothings/stb/6b5799bae8a1fe3792691ef4b72ae26434c3e799/stb_truetype.h"
    "${STB_DIR}/stb_truetype.h"
    428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f)
