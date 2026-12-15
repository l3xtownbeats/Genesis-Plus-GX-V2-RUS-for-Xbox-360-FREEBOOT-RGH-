#include "background_dds.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <limits>
#include <vector>

namespace {
constexpr uint32_t DDS_MAGIC = 0x20534444U;
constexpr uint32_t DDS_HEADER_BYTES = 124U;
constexpr uint32_t DDS_PIXEL_FORMAT_DXT1 = 0x31545844U;
constexpr uint32_t DDS_FOURCC_FLAG = 0x00000004U;

uint32_t read_le32(const uint8_t* bytes)
{
    return static_cast<uint32_t>(bytes[0]) |
           (static_cast<uint32_t>(bytes[1]) << 8U) |
           (static_cast<uint32_t>(bytes[2]) << 16U) |
           (static_cast<uint32_t>(bytes[3]) << 24U);
}
}

extern "C" bool gx_xbox360_background_load(gx_xbox360_background *background, const char *path)
{
    if (background == nullptr || path == nullptr)
        return false;
    gx_xbox360_background_free(background);

    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;

    std::array<uint8_t, 128> header{};
    input.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (!input || read_le32(header.data()) != DDS_MAGIC ||
        read_le32(header.data() + 4) != DDS_HEADER_BYTES)
        return false;

    const uint32_t height = read_le32(header.data() + 12);
    const uint32_t width = read_le32(header.data() + 16);
    const uint32_t pixel_flags = read_le32(header.data() + 80);
    const uint32_t fourcc = read_le32(header.data() + 84);
    if (width == 0 || height == 0 ||
        width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
        (pixel_flags & DDS_FOURCC_FLAG) == 0 || fourcc != DDS_PIXEL_FORMAT_DXT1)
        return false;

    const uint32_t block_columns = (width + 3U) / 4U;
    const uint32_t block_rows = (height + 3U) / 4U;
    const uint64_t row_bytes_64 = static_cast<uint64_t>(block_columns) * 8U;
    const uint64_t image_bytes_64 = row_bytes_64 * block_rows;
    if (row_bytes_64 > std::numeric_limits<uint32_t>::max() ||
        image_bytes_64 > std::numeric_limits<size_t>::max())
        return false;

    const uint32_t row_bytes = static_cast<uint32_t>(row_bytes_64);
    std::vector<uint8_t> image(static_cast<size_t>(image_bytes_64));
    input.read(reinterpret_cast<char*>(image.data()), static_cast<std::streamsize>(image.size()));
    if (input.gcount() != static_cast<std::streamsize>(image.size()))
        return false;

    const NTSTATUS status = xsdk_texture_create(
        &background->texture, XSDK_FORMAT_DXT1, width, height, 1, true);
    if (!NT_SUCCESS(status))
        return false;

    xsdk_texture_upload_rows(&background->texture, 0, 0, block_rows, image.data(), row_bytes);
    background->ready = true;
    return true;
}

extern "C" void gx_xbox360_background_free(gx_xbox360_background *background)
{
    if (background == nullptr)
        return;
    if (background->ready)
        xsdk_texture_free(&background->texture);
    background->texture = {};
    background->ready = false;
}
