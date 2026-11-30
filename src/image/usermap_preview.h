#pragma once

#include "pch.h"

namespace image
{
namespace preview
{
struct DeviceFunctions
{
    D3DDevice **device;
    void (*sync)();
    void (*waitIdle)(D3DDevice *);
    void (*invalidate)(D3DDevice *, void *, unsigned int);
    unsigned int (*reserve)(D3DDevice *);
};

// Loads a preview DDS (see preview_dds.h) into an existing 512x512 DXT1 texture.
// Blocks until the render thread and GPU are idle. Never throws; returns false
// and leaves the texture untouched if the file is missing or malformed.
bool UploadDDS(const std::string &path, D3DBaseTexture *texture, unsigned char *pixels, unsigned int width,
               unsigned int height, const DeviceFunctions &backend);
} // namespace preview
} // namespace image
