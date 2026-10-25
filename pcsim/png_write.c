/*
 * Minimal PNG writer (RGBA8, non-interlaced) for the HoloCubic PC simulator.
 * Uses zlib for the IDAT deflate stream; everything else is plain C.
 */
#include "png_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

static void put_be32(uint8_t *dst, uint32_t value)
{
    dst[0] = (uint8_t)((value >> 24) & 0xFFU);
    dst[1] = (uint8_t)((value >> 16) & 0xFFU);
    dst[2] = (uint8_t)((value >> 8) & 0xFFU);
    dst[3] = (uint8_t)(value & 0xFFU);
}

static int write_chunk(FILE *file, const char type[4],
                       const uint8_t *data, uint32_t length)
{
    uint8_t header[8];
    uint8_t crc_bytes[4];
    uLong crc;

    put_be32(header, length);
    memcpy(&header[4], type, 4);
    if (fwrite(header, 1, sizeof(header), file) != sizeof(header))
    {
        return -1;
    }
    if (length > 0 && data != NULL &&
        fwrite(data, 1, length, file) != length)
    {
        return -1;
    }

    crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, (const Bytef *)type, 4);
    if (length > 0 && data != NULL)
    {
        crc = crc32(crc, data, length);
    }
    put_be32(crc_bytes, (uint32_t)crc);
    if (fwrite(crc_bytes, 1, sizeof(crc_bytes), file) != sizeof(crc_bytes))
    {
        return -1;
    }
    return 0;
}

int png_write_argb8888(const char *path, const uint32_t *argb,
                       int width, int height)
{
    static const uint8_t signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    uint8_t ihdr[13];
    uint8_t *raw = NULL;
    uint8_t *compressed = NULL;
    uLongf compressed_len;
    size_t stride;
    size_t raw_len;
    int rc = -1;
    int x;
    int y;
    FILE *file = NULL;

    if (path == NULL || argb == NULL || width <= 0 || height <= 0)
    {
        return -1;
    }

    stride = (size_t)width * 4U;
    raw_len = (stride + 1U) * (size_t)height;
    raw = (uint8_t *)malloc(raw_len);
    if (raw == NULL)
    {
        return -1;
    }

    for (y = 0; y < height; ++y)
    {
        uint8_t *row = raw + (size_t)y * (stride + 1U);
        row[0] = 0; /* filter type: none */
        for (x = 0; x < width; ++x)
        {
            uint32_t pixel = argb[(size_t)y * (size_t)width + (size_t)x];
            uint8_t *dst = row + 1U + (size_t)x * 4U;
            dst[0] = (uint8_t)((pixel >> 16) & 0xFFU); /* R */
            dst[1] = (uint8_t)((pixel >> 8) & 0xFFU);  /* G */
            dst[2] = (uint8_t)(pixel & 0xFFU);         /* B */
            dst[3] = 0xFFU;                            /* A (opaque) */
        }
    }

    compressed_len = compressBound((uLong)raw_len);
    compressed = (uint8_t *)malloc((size_t)compressed_len);
    if (compressed == NULL)
    {
        goto done;
    }
    if (compress2(compressed, &compressed_len, raw, (uLong)raw_len, 6) != Z_OK)
    {
        goto done;
    }

    file = fopen(path, "wb");
    if (file == NULL)
    {
        goto done;
    }
    if (fwrite(signature, 1, sizeof(signature), file) != sizeof(signature))
    {
        goto done;
    }

    put_be32(&ihdr[0], (uint32_t)width);
    put_be32(&ihdr[4], (uint32_t)height);
    ihdr[8] = 8;  /* bit depth */
    ihdr[9] = 6;  /* color type: RGBA */
    ihdr[10] = 0; /* compression: deflate */
    ihdr[11] = 0; /* filter method: adaptive */
    ihdr[12] = 0; /* interlace: none */
    if (write_chunk(file, "IHDR", ihdr, sizeof(ihdr)) != 0)
    {
        goto done;
    }
    if (write_chunk(file, "IDAT", compressed, (uint32_t)compressed_len) != 0)
    {
        goto done;
    }
    if (write_chunk(file, "IEND", NULL, 0) != 0)
    {
        goto done;
    }
    rc = 0;

done:
    if (file != NULL)
    {
        if (fclose(file) != 0)
        {
            rc = -1;
        }
    }
    free(compressed);
    free(raw);
    return rc;
}
