#include "bmp_image.h"
#include "pack_defines.h"

#include <cstdint>
#include <fstream>
#include <vector>

using namespace std;

namespace img_lib {

PACKED_STRUCT_BEGIN BitmapFileHeader {
    char signature[2];
    uint32_t file_size;
    uint32_t reserved;
    uint32_t data_offset;
}
PACKED_STRUCT_END

PACKED_STRUCT_BEGIN BitmapInfoHeader {
    uint32_t header_size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bits_per_pixel;
    uint32_t compression;
    uint32_t image_size;
    int32_t x_pixels_per_meter;
    int32_t y_pixels_per_meter;
    uint32_t colors_used;
    uint32_t important_colors;
}
PACKED_STRUCT_END

static int GetBMPStride(int w) {
    return 4 * ((w * 3 + 3) / 4);
}

static_assert(sizeof(BitmapFileHeader) == 14);
static_assert(sizeof(BitmapInfoHeader) == 40);

bool SaveBMP(const Path& file, const Image& image) {
    if (!image) {
        return false;
    }

    const int width = image.GetWidth();
    const int height = image.GetHeight();
    const int stride = GetBMPStride(width);
    const uint32_t image_size = static_cast<uint32_t>(stride) *
                                static_cast<uint32_t>(height);

    const BitmapFileHeader file_header{
        {'B', 'M'},
        static_cast<uint32_t>(sizeof(BitmapFileHeader) +
                              sizeof(BitmapInfoHeader)) + image_size,
        0,
        static_cast<uint32_t>(sizeof(BitmapFileHeader) +
                              sizeof(BitmapInfoHeader))
    };

    const BitmapInfoHeader info_header{
        sizeof(BitmapInfoHeader),
        width,
        height,
        1,
        24,
        0,
        image_size,
        11811,
        11811,
        0,
        0x1000000
    };

    ofstream out(file, ios::binary);
    if (!out) {
        return false;
    }

    out.write(reinterpret_cast<const char*>(&file_header),
              sizeof(file_header));
    out.write(reinterpret_cast<const char*>(&info_header),
              sizeof(info_header));

    vector<char> buffer(static_cast<size_t>(stride), 0);

    for (int y = height - 1; y >= 0; --y) {
        const Color* line = image.GetLine(y);

        for (int x = 0; x < width; ++x) {
            buffer[x * 3 + 0] = static_cast<char>(
                to_integer<unsigned char>(line[x].b));
            buffer[x * 3 + 1] = static_cast<char>(
                to_integer<unsigned char>(line[x].g));
            buffer[x * 3 + 2] = static_cast<char>(
                to_integer<unsigned char>(line[x].r));
        }

        out.write(buffer.data(), stride);
        if (!out) {
            return false;
        }
    }

    return out.good();
}

Image LoadBMP(const Path& file) {
    ifstream in(file, ios::binary);
    if (!in) {
        return {};
    }

    BitmapFileHeader file_header{};
    BitmapInfoHeader info_header{};

    in.read(reinterpret_cast<char*>(&file_header), sizeof(file_header));
    if (!in || file_header.signature[0] != 'B' ||
        file_header.signature[1] != 'M') {
        return {};
    }

    in.read(reinterpret_cast<char*>(&info_header), sizeof(info_header));
    if (!in) {
        return {};
    }

    if (info_header.header_size != sizeof(BitmapInfoHeader) ||
        info_header.width <= 0 ||
        info_header.height <= 0 ||
        info_header.planes != 1 ||
        info_header.bits_per_pixel != 24 ||
        info_header.compression != 0 ||
        file_header.data_offset != sizeof(BitmapFileHeader) +
                                   sizeof(BitmapInfoHeader)) {
        return {};
    }

    const int width = info_header.width;
    const int height = info_header.height;
    const int stride = GetBMPStride(width);
    const uint32_t expected_image_size =
        static_cast<uint32_t>(stride) * static_cast<uint32_t>(height);

    if (info_header.image_size != expected_image_size ||
        file_header.file_size != file_header.data_offset +
                                 expected_image_size) {
        return {};
    }

    Image result(width, height, Color::Black());
    vector<char> buffer(static_cast<size_t>(stride));

    for (int row = 0; row < height; ++row) {
        in.read(buffer.data(), stride);
        if (!in) {
            return {};
        }

        Color* line = result.GetLine(height - 1 - row);

        for (int x = 0; x < width; ++x) {
            line[x].b = static_cast<byte>(
                static_cast<unsigned char>(buffer[x * 3 + 0]));
            line[x].g = static_cast<byte>(
                static_cast<unsigned char>(buffer[x * 3 + 1]));
            line[x].r = static_cast<byte>(
                static_cast<unsigned char>(buffer[x * 3 + 2]));
            line[x].a = byte{255};
        }
    }

    return result;
}

}  // namespace img_lib
