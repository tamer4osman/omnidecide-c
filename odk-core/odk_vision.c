/* SPDX-License-Identifier: Apache-2.0 */
/* SPDX-FileCopyrightText: 2026 Tamer Osman */

/*
 * odk_vision.c - deterministic image fingerprint.
 *
 * Source pixels are area-averaged directly onto a 24x24 grid:
 * deterministic and dependency-free.  The brightness/colour/aspect
 * buckets are coarse thresholds, so they are robust to small
 * resampling differences.
 *
 * Never fails: any degenerate input degrades to the bare marker "image".
 *
 */

#include "odk_internal.h"

#include <stdio.h>
#include <stdlib.h>

#define ODK_SIGNATURE_GRID 24
#define ODK_LUMA_DARK_THRESHOLD 85.0
#define ODK_LUMA_BRIGHT_THRESHOLD 170.0
#define ODK_NEUTRAL_SPREAD_THRESHOLD 24.0
#define ODK_ASPECT_TOLERANCE 0.05

static const char *vision_aspect_label(int width, int height)
{
    double bigger;
    if (width <= 0 || height <= 0) {
        return "unknown";
    }
    bigger = (double)(width > height ? width : height);
    if (fabs((double)(width - height)) <= ODK_ASPECT_TOLERANCE * bigger) {
        return "square";
    }
    if (height > width) {
        return "portrait";
    }
    return "landscape";
}

static const char *vision_color_label(double avg_r, double avg_g, double avg_b)
{
    double channel_max = avg_r;
    double channel_min = avg_r;
    double spread;
    if (avg_g > channel_max) {
        channel_max = avg_g;
    }
    if (avg_b > channel_max) {
        channel_max = avg_b;
    }
    if (avg_g < channel_min) {
        channel_min = avg_g;
    }
    if (avg_b < channel_min) {
        channel_min = avg_b;
    }
    spread = channel_max - channel_min;
    if (spread < ODK_NEUTRAL_SPREAD_THRESHOLD) {
        return "neutral";
    }
    if (channel_max == avg_r) {
        return "reddish";
    }
    if (channel_max == avg_g) {
        return "greenish";
    }
    return "bluish";
}

odk_status odk_describe_image(const odk_image *image, char *buf, size_t cap,
                              odk_error *err)
{
    double avg_r = 0.0;
    double avg_g = 0.0;
    double avg_b = 0.0;
    double luma;
    const char *brightness;
    const char *color;
    const char *aspect;
    int cell;
    int usable;
    int width;
    int height;
    const unsigned char *rgb;

    if (buf == NULL || cap == 0) {
        if (err != NULL) {
            snprintf(err->text, sizeof(err->text), "signature buffer missing");
        }
        return ODK_ERR_ARGUMENT;
    }
    buf[0] = '\0';

    usable = image != NULL && image->rgb != NULL && image->width > 0 &&
             image->height > 0;
    if (usable) {
        uint64_t area = (uint64_t)image->width * (uint64_t)image->height;
        if (area > (uint64_t)262144) { /* bounded work: 512x512 megapixels guard */
            usable = 0;
        }
    }
    if (!usable) {
        if (snprintf(buf, cap, "image") >= (int)cap) {
            buf[0] = '\0';
            if (err != NULL) {
                snprintf(err->text, sizeof(err->text),
                         "signature buffer too small");
            }
            return ODK_ERR_ARGUMENT;
        }
        return ODK_OK;
    }

    width = image->width;
    height = image->height;
    rgb = image->rgb;

    for (cell = 0; cell < ODK_SIGNATURE_GRID * ODK_SIGNATURE_GRID; cell++) {
        int cx = cell % ODK_SIGNATURE_GRID;
        int cy = cell / ODK_SIGNATURE_GRID;
        long x0 = (long)cx * width / ODK_SIGNATURE_GRID;
        long x1 = (long)(cx + 1) * width / ODK_SIGNATURE_GRID;
        long y0 = (long)cy * height / ODK_SIGNATURE_GRID;
        long y1 = (long)(cy + 1) * height / ODK_SIGNATURE_GRID;
        long x;
        long y;
        double sum_r = 0.0;
        double sum_g = 0.0;
        double sum_b = 0.0;
        long pixels;
        if (x1 <= x0) {
            x1 = x0 + 1;
        }
        if (y1 <= y0) {
            y1 = y0 + 1;
        }
        if (x1 > width) {
            x1 = width;
        }
        if (y1 > height) {
            y1 = height;
        }
        pixels = (x1 - x0) * (y1 - y0);
        if (pixels <= 0) {
            continue;
        }
        for (y = y0; y < y1; y++) {
            const unsigned char *row = rgb + ((size_t)y * (size_t)width) * 3;
            for (x = x0; x < x1; x++) {
                sum_r += row[(size_t)x * 3 + 0];
                sum_g += row[(size_t)x * 3 + 1];
                sum_b += row[(size_t)x * 3 + 2];
            }
        }
        avg_r += sum_r / (double)pixels;
        avg_g += sum_g / (double)pixels;
        avg_b += sum_b / (double)pixels;
    }
    avg_r /= (double)(ODK_SIGNATURE_GRID * ODK_SIGNATURE_GRID);
    avg_g /= (double)(ODK_SIGNATURE_GRID * ODK_SIGNATURE_GRID);
    avg_b /= (double)(ODK_SIGNATURE_GRID * ODK_SIGNATURE_GRID);

    luma = 0.299 * avg_r + 0.587 * avg_g + 0.114 * avg_b;
    if (luma < ODK_LUMA_DARK_THRESHOLD) {
        brightness = "dark";
    } else if (luma < ODK_LUMA_BRIGHT_THRESHOLD) {
        brightness = "midtone";
    } else {
        brightness = "bright";
    }
    color = vision_color_label(avg_r, avg_g, avg_b);
    aspect = vision_aspect_label(width, height);

    if (snprintf(buf, cap, "image %s %s %s %dx%d", brightness, color, aspect,
                 width, height) >= (int)cap) {
        buf[0] = '\0';
        if (err != NULL) {
            snprintf(err->text, sizeof(err->text),
                     "signature buffer too small");
        }
        return ODK_ERR_ARGUMENT;
    }
    return ODK_OK;
}

/* ------------------------------------------------------------------ */
/* Layout analysis (opt-in image_layout channel, 2.1.0)                */
/*                                                                    */
/* Everything below is integer arithmetic with a fixed iteration       */
/* order, so the numbers are bit-identical across platforms and        */
/* optimization levels.  The source pixels are area-averaged onto a    */
/* working grid whose longest side is at most ODK_LAYOUT_MAX_DIM       */
/* cells; one grid cell keeps the BT.601 integer luma of the average   */
/* of its source pixels.                                               */
/* ------------------------------------------------------------------ */

#define ODK_LAYOUT_MAX_DIM 200
#define ODK_LAYOUT_AREA_BOUND 262144   /* same 512x512 bound as the fingerprint */
#define ODK_LAYOUT_INK_ROW_DEN 100     /* ink row: >= 2% of grid width dark  */
#define ODK_LAYOUT_INK_ROW_NUM 2
#define ODK_LAYOUT_INK_COL_DEN 100     /* ink column: >= 2% of text rows dark */
#define ODK_LAYOUT_INK_COL_NUM 2
#define ODK_LAYOUT_GUTTER_MIN 2        /* min quiet-column run separating two
                                          column groups (grid columns)      */
#define ODK_LAYOUT_REGULAR_NUM 5       /* |gap - median| * 5 <= median: the
                                          20% line-spacing tolerance        */

int odk_vision_layout_token(const odk_image_layout *ly, char *buf, size_t cap)
{
    int n;
    if (buf == NULL || cap == 0 || ly == NULL) {
        return -1;
    }
    n = snprintf(buf, cap, "layout lines=%d cols=%d regular=%d ink=%d",
                 ly->lines, ly->columns, ly->regular, ly->ink_permille);
    if (n < 0 || (size_t)n >= cap) {
        buf[0] = '\0';
        return -1;
    }
    return 0;
}

/* Median of a small integer array (lower median for even counts; the
 * caller owns sorting order, we sort ascending in place first). */
static int layout_median(int *values, int count)
{
    int i;
    int j;
    for (i = 1; i < count; i++) {
        int v = values[i];
        for (j = i - 1; j >= 0 && values[j] > v; j--) {
            values[j + 1] = values[j];
        }
        values[j + 1] = v;
    }
    return values[(count - 1) / 2];
}

odk_status odk_describe_image_layout(const odk_image *image,
                                     odk_image_layout *out, odk_error *err)
{
    static const unsigned char kZero[sizeof(odk_image_layout)] = {0};
    int wd = 0;
    int hd = 0;
    unsigned char *gray = NULL;
    unsigned char *ink = NULL;
    int *row_ink = NULL;
    int *col_ink = NULL;
    int *band_start = NULL;
    int *band_end = NULL;
    int *heights = NULL;
    int *gaps = NULL;
    long hist[256];
    long total = 0;
    long sum_all = 0;
    int threshold = 0;
    long ink_count = 0;
    int band_count = 0;
    int text_rows = 0;
    int col_runs = 0;
    int i;
    int x;
    int y;

    if (out == NULL) {
        if (err != NULL) {
            snprintf(err->text, sizeof(err->text), "layout out missing");
        }
        return ODK_ERR_ARGUMENT;
    }
    memcpy(out, kZero, sizeof(*out));

    if (image == NULL || image->rgb == NULL || image->width <= 0 ||
        image->height <= 0 ||
        (uint64_t)image->width * (uint64_t)image->height >
            (uint64_t)ODK_LAYOUT_AREA_BOUND) {
        return ODK_OK; /* degenerate input degrades to zeroed fields */
    }

    /* Working grid: at most ODK_LAYOUT_MAX_DIM cells on the long side,
     * preserving aspect ratio; every cell is the integer-rounded average
     * of its source rectangle. */
    {
        int longer = image->width > image->height ? image->width
                                                  : image->height;
        int scale = (longer + ODK_LAYOUT_MAX_DIM - 1) / ODK_LAYOUT_MAX_DIM;
        wd = (image->width + scale - 1) / scale;
        hd = (image->height + scale - 1) / scale;
    }
    total = (long)wd * (long)hd;

    gray = calloc((size_t)total, 1);
    ink = calloc((size_t)total, 1);
    row_ink = calloc((size_t)hd, sizeof(int));
    col_ink = calloc((size_t)wd, sizeof(int));
    band_start = calloc((size_t)hd, sizeof(int));
    band_end = calloc((size_t)hd, sizeof(int));
    heights = calloc((size_t)hd, sizeof(int));
    gaps = calloc((size_t)hd, sizeof(int));
    if (gray == NULL || ink == NULL || row_ink == NULL || col_ink == NULL ||
        band_start == NULL || band_end == NULL || heights == NULL ||
        gaps == NULL) {
        free(gray);
        free(ink);
        free(row_ink);
        free(col_ink);
        free(band_start);
        free(band_end);
        free(heights);
        free(gaps);
        if (err != NULL) {
            snprintf(err->text, sizeof(err->text), "out of memory");
        }
        return ODK_ERR_MEMORY;
    }
    memset(hist, 0, sizeof(hist));

    /* 1. grid luma + histogram */
    for (y = 0; y < hd; y++) {
        long y0 = (long)y * image->height / hd;
        long y1 = (long)(y + 1) * image->height / hd;
        if (y1 <= y0) {
            y1 = y0 + 1;
        }
        for (x = 0; x < wd; x++) {
            long x0 = (long)x * image->width / wd;
            long x1 = (long)(x + 1) * image->width / wd;
            long r = 0;
            long g = 0;
            long b = 0;
            long n = 0;
            long luma_sum;
            long px;
            if (x1 <= x0) {
                x1 = x0 + 1;
            }
            for (px = y0; px < y1; px++) {
                const unsigned char *row =
                    image->rgb + ((size_t)px * (size_t)image->width) * 3;
                long sx;
                for (sx = x0; sx < x1; sx++) {
                    r += row[(size_t)sx * 3 + 0];
                    g += row[(size_t)sx * 3 + 1];
                    b += row[(size_t)sx * 3 + 2];
                    n++;
                }
            }
            /* integer BT.601 luma of the cell average, rounded to
             * nearest: 299R + 587G + 114B over 1000 */
            luma_sum = 299 * (r / n) + 587 * (g / n) + 114 * (b / n);
            {
                int gray_v = (int)((luma_sum + 500) / 1000);
                if (gray_v < 0) {
                    gray_v = 0;
                }
                if (gray_v > 255) {
                    gray_v = 255;
                }
                gray[(size_t)y * (size_t)wd + (size_t)x] =
                    (unsigned char)gray_v;
                hist[gray_v]++;
            }
        }
    }
    for (i = 0; i < 256; i++) {
        sum_all += (long)i * hist[i];
    }

    /* 2. integer Otsu threshold (first maximum wins on ties).  A
     * single-valued image never enters the loop body, so threshold
     * stays 0 and no pixel is ink. */
    {
        long w_b = 0;
        long sum_b = 0;
        double best = -1.0;
        long t;
        for (t = 0; t < 255; t++) {
            long w_f;
            double m_b;
            double m_f;
            double between;
            w_b += hist[t];
            if (w_b == 0) {
                continue;
            }
            w_f = total - w_b;
            if (w_f == 0) {
                break;
            }
            sum_b += (long)t * hist[t];
            m_b = (double)sum_b / (double)w_b;
            m_f = (double)(sum_all - sum_b) / (double)w_f;
            between = (double)w_b * (double)w_f * (m_b - m_f) * (m_b - m_f);
            if (between > best) {
                best = between;
                threshold = (int)t;
            }
        }
    }

    /* 3. binarize + polarity correction (documents may be
     * dark-on-light or light-on-dark).  Class B is gray <= threshold,
     * so a two-level image (e.g. bars at luma 20 on paper 255) puts
     * the dark level in the ink class. */
    for (i = 0; i < (int)total; i++) {
        if (gray[i] <= threshold) {
            ink[i] = 1;
            ink_count++;
        }
    }
    if (ink_count * 2 > total) {
        ink_count = total - ink_count;
        for (i = 0; i < (int)total; i++) {
            ink[i] = !ink[i];
        }
    }
    out->ink_permille = total > 0 ? (int)((ink_count * 1000) / total) : 0;
    if (ink_count == 0) {
        goto done; /* uniform image: zeroed layout, ink_permille 0 */
    }

    /* 4. text-line bands from the horizontal projection */
    for (y = 0; y < hd; y++) {
        for (x = 0; x < wd; x++) {
            if (ink[(size_t)y * (size_t)wd + (size_t)x]) {
                row_ink[y]++;
            }
        }
    }
    {
        int row_min = (wd * ODK_LAYOUT_INK_ROW_NUM + ODK_LAYOUT_INK_ROW_DEN -
                       1) /
                      ODK_LAYOUT_INK_ROW_DEN;
        if (row_min < 1) {
            row_min = 1;
        }
        for (y = 0; y < hd; y++) {
            if (row_ink[y] >= row_min) {
                if (band_count == 0 || band_end[band_count - 1] < y - 1) {
                    band_start[band_count] = y;
                    band_end[band_count] = y;
                    band_count++;
                } else {
                    band_end[band_count - 1] = y;
                }
            }
        }
    }
    out->lines = band_count;
    for (i = 0; i < band_count; i++) {
        heights[i] = band_end[i] - band_start[i] + 1;
        text_rows += heights[i];
    }
    if (band_count > 0) {
        out->line_height = layout_median(heights, band_count);
    }
    if (band_count >= 2) {
        int regular = 1;
        for (i = 1; i < band_count; i++) {
            gaps[i - 1] = band_start[i] - band_end[i - 1] - 1;
        }
        out->line_gap = layout_median(gaps, band_count - 1);
        if (band_count >= 3) {
            int m = out->line_gap;
            for (i = 1; i < band_count; i++) {
                int diff = gaps[i - 1] - m;
                if (diff < 0) {
                    diff = -diff;
                }
                if (diff * ODK_LAYOUT_REGULAR_NUM > m) {
                    regular = 0;
                    break;
                }
            }
            out->regular = regular;
        }
    }

    /* 5. column groups from the vertical projection over band rows */
    for (i = 0; i < band_count; i++) {
        for (y = band_start[i]; y <= band_end[i]; y++) {
            for (x = 0; x < wd; x++) {
                if (ink[(size_t)y * (size_t)wd + (size_t)x]) {
                    col_ink[x]++;
                }
            }
        }
    }
    {
        int col_min = (text_rows * ODK_LAYOUT_INK_COL_NUM +
                       ODK_LAYOUT_INK_COL_DEN - 1) /
                      ODK_LAYOUT_INK_COL_DEN;
        int last_ink_col = -1;
        if (col_min < 1) {
            col_min = 1;
        }
        col_runs = 0;
        for (x = 0; x < wd; x++) {
            if (col_ink[x] >= col_min) {
                if (col_runs == 0) {
                    col_runs = 1;
                } else if (x - last_ink_col > ODK_LAYOUT_GUTTER_MIN) {
                    col_runs++;
                }
                last_ink_col = x;
            }
        }
    }
    out->columns = col_runs;

done:
    free(gray);
    free(ink);
    free(row_ink);
    free(col_ink);
    free(band_start);
    free(band_end);
    free(heights);
    free(gaps);
    return ODK_OK;
}
