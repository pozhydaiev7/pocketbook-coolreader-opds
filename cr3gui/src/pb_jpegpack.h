/*
 * The pictures of a book made of a PDF or a DjVu packed as JPEG (pb_pdftext.cpp, pb_djvutext.cpp).
 *
 * MuPDF packs a progressive JPEG: the same coefficients in several passes, a few hundredths smaller and several times slower to
 * make and to show. On InkPad 4 twenty photographs took 5.4 s of the 13.4 s a PDF took to become a book. A plain JPEG of the same
 * quality, with the same tables and the same sampling, gives the same pixels.
 */
#ifndef PB_JPEGPACK_H_INCLUDED
#define PB_JPEGPACK_H_INCLUDED

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <jpeglib.h>
#include <mupdf/fitz.h>

namespace {

struct PackError {
    jpeg_error_mgr pub;     // (first: the library knows this part alone)
    jmp_buf back;
};

void packFailed(j_common_ptr info)
{
    longjmp(((PackError *)info->err)->back, 1);
}

void packQuiet(j_common_ptr)
{
}

/// The pixels packed into memory of malloc(); false when they cannot be.
bool packPixels(const unsigned char * samples, int w, int h, int n, ptrdiff_t stride, int xres, int yres, int quality,
                unsigned char ** data, unsigned long * length)
{
    jpeg_compress_struct info;
    PackError error;
    *data = NULL;
    *length = 0;
    info.err = jpeg_std_error(&error.pub);
    error.pub.error_exit = packFailed;
    error.pub.output_message = packQuiet;
    if (setjmp(error.back)) {
        // (the memory asked for so far is not given back: when it had grown, *data is the first piece, freed by the library already)
        jpeg_destroy_compress(&info);
        *data = NULL;
        return false;
    }
    jpeg_create_compress(&info);
    jpeg_mem_dest(&info, data, length);
    info.image_width = w;
    info.image_height = h;
    info.input_components = n;
    info.in_color_space = n == 3 ? JCS_RGB : JCS_GRAYSCALE;
    jpeg_set_defaults(&info);
    // as MuPDF has it (fz_write_pixmap_as_jpeg), but for jpeg_simple_progression()
    jpeg_set_quality(&info, quality, FALSE);
    info.density_unit = 1;
    info.X_density = xres;
    info.Y_density = yres;
    info.comp_info[0].h_samp_factor = 1;
    info.comp_info[0].v_samp_factor = 1;
    jpeg_start_compress(&info, TRUE);
    while (info.next_scanline < info.image_height) {
        JSAMPROW row = (JSAMPROW)(samples + info.next_scanline * stride);
        jpeg_write_scanlines(&info, &row, 1);
    }
    jpeg_finish_compress(&info);
    jpeg_destroy_compress(&info);
    return true;
}

/// In place of fz_new_buffer_from_pixmap_as_jpeg(), within fz_try() as it was.
fz_buffer * packJpeg(fz_context * ctx, fz_pixmap * pix, int quality)
{
    const int n = fz_pixmap_components(ctx, pix), w = fz_pixmap_width(ctx, pix), h = fz_pixmap_height(ctx, pix);
    if ((n != 1 && n != 3) || w < 1 || h < 1 || w > 65500 || h > 65500
            || (n == 3 && fz_pixmap_colorspace(ctx, pix) != fz_device_rgb(ctx)))
        return fz_new_buffer_from_pixmap_as_jpeg(ctx, pix, fz_default_color_params, quality, 0);
    unsigned char * data = NULL;
    unsigned long length = 0;
    if (!packPixels(fz_pixmap_samples(ctx, pix), w, h, n, fz_pixmap_stride(ctx, pix), pix->xres, pix->yres, quality, &data, &length))
        fz_throw(ctx, FZ_ERROR_GENERIC, "a picture is not packed");
    fz_buffer * packed = NULL;
    fz_var(packed);
    fz_try(ctx)
        packed = fz_new_buffer_from_copied_data(ctx, data, length);
    fz_always(ctx)
        free(data);
    fz_catch(ctx)
        fz_rethrow(ctx);
    return packed;
}

} // namespace

#endif // PB_JPEGPACK_H_INCLUDED
