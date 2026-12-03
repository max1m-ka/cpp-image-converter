#include "jpeg_image.h"

#include <cstddef>
#include <cstdio>
#include <setjmp.h>
#include <vector>

#include <jpeglib.h>

using namespace std;

namespace img_lib {

struct my_error_mgr {
    jpeg_error_mgr pub;
    jmp_buf setjmp_buffer;
};

using my_error_ptr = my_error_mgr*;

METHODDEF(void)
my_error_exit(j_common_ptr cinfo) {
    my_error_ptr myerr = reinterpret_cast<my_error_ptr>(cinfo->err);
    longjmp(myerr->setjmp_buffer, 1);
}

bool SaveJPEG(const Path& file, const Image& image) {
    if (!image) {
        return false;
    }

    jpeg_compress_struct cinfo{};
    my_error_mgr jerr{};

    vector<JSAMPLE> row_buffer(
        static_cast<size_t>(image.GetWidth()) * 3
    );
    JSAMPROW row_pointer[1] = {row_buffer.data()};

    FILE* outfile = nullptr;

#ifdef _MSC_VER
    outfile = _wfopen(file.wstring().c_str(), L"wb");
#else
    outfile = fopen(file.string().c_str(), "wb");
#endif

    if (outfile == nullptr) {
        return false;
    }

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = my_error_exit;

    if (setjmp(jerr.setjmp_buffer)) {
        jpeg_destroy_compress(&cinfo);
        fclose(outfile);
        return false;
    }

    jpeg_create_compress(&cinfo);

    jpeg_stdio_dest(&cinfo, outfile);

    cinfo.image_width = static_cast<JDIMENSION>(
        image.GetWidth()
    );

    cinfo.image_height = static_cast<JDIMENSION>(
        image.GetHeight()
    );

    cinfo.input_components = 3;
    cinfo.in_color_space = JCS_RGB;

    jpeg_set_defaults(&cinfo);

    jpeg_start_compress(&cinfo, TRUE);

    while (cinfo.next_scanline < cinfo.image_height) {
        const int y = static_cast<int>(cinfo.next_scanline);
        const Color* line = image.GetLine(y);

        for (int x = 0; x < image.GetWidth(); ++x) {
            row_buffer[x * 3 + 0] =
                static_cast<JSAMPLE>(
                    to_integer<unsigned int>(line[x].r)
                );

            row_buffer[x * 3 + 1] =
                static_cast<JSAMPLE>(
                    to_integer<unsigned int>(line[x].g)
                );

            row_buffer[x * 3 + 2] =
                static_cast<JSAMPLE>(
                    to_integer<unsigned int>(line[x].b)
                );
        }

        if (jpeg_write_scanlines(
                &cinfo, row_pointer, 1
            ) != 1) {

            jpeg_abort_compress(&cinfo);
            jpeg_destroy_compress(&cinfo);
            fclose(outfile);
            return false;
        }
    }

    jpeg_finish_compress(&cinfo);

    const int close_result = fclose(outfile);

    jpeg_destroy_compress(&cinfo);

    return close_result == 0;
}

void SaveSсanlineToImage(
    const JSAMPLE* row,
    int y,
    Image& out_image
) {
    Color* line = out_image.GetLine(y);

    for (int x = 0; x < out_image.GetWidth(); ++x) {
        const JSAMPLE* pixel = row + x * 3;

        line[x] = Color{
            byte{pixel[0]},
            byte{pixel[1]},
            byte{pixel[2]},
            byte{255}
        };
    }
}

Image LoadJPEG(const Path& file) {
    jpeg_decompress_struct cinfo;
    my_error_mgr jerr;

    FILE* infile;
    JSAMPARRAY buffer;
    int row_stride;

#ifdef _MSC_VER
    if ((infile = _wfopen(
            file.wstring().c_str(), L"rb"
        )) == nullptr) {
#else
    if ((infile = fopen(
            file.string().c_str(), "rb"
        )) == nullptr) {
#endif
        return {};
    }

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = my_error_exit;

    if (setjmp(jerr.setjmp_buffer)) {
        jpeg_destroy_decompress(&cinfo);
        fclose(infile);
        return {};
    }

    jpeg_create_decompress(&cinfo);

    jpeg_stdio_src(&cinfo, infile);

    (void)jpeg_read_header(&cinfo, TRUE);

    cinfo.out_color_space = JCS_RGB;
    cinfo.output_components = 3;

    (void)jpeg_start_decompress(&cinfo);

    row_stride = cinfo.output_width * cinfo.output_components;

    buffer = (*cinfo.mem->alloc_sarray)(
        reinterpret_cast<j_common_ptr>(&cinfo),
        JPOOL_IMAGE,
        row_stride,
        1
    );

    Image result(
        cinfo.output_width,
        cinfo.output_height,
        Color::Black()
    );

    while (cinfo.output_scanline < cinfo.output_height) {
        const int y = static_cast<int>(cinfo.output_scanline);

        (void)jpeg_read_scanlines(&cinfo, buffer, 1);

        SaveSсanlineToImage(buffer[0], y, result);
    }

    (void)jpeg_finish_decompress(&cinfo);

    jpeg_destroy_decompress(&cinfo);
    fclose(infile);

    return result;
}

} // namespace img_lib
