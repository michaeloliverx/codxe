#include "pch.h"
#include "usermap_preview.h"
#include "preview_dds.h"
#include "xenos_texture.h"

namespace image
{
namespace preview
{
namespace
{
void InvalidateIW3(D3DDevice *device, unsigned char *pixels, unsigned int size, unsigned int (*reserve)(D3DDevice *))
{
    // TU4's SDK inlines the range invalidation command. Its push-buffer fields
    // are at 0x30/0x38; reserve through the game's SDK if the buffer is full.
    unsigned int *fields = reinterpret_cast<unsigned int *>(device);
    unsigned int current = fields[12];
    if (current > fields[14])
        current = reserve(device);
    volatile unsigned int *commands = reinterpret_cast<volatile unsigned int *>(current);
    const unsigned int address = reinterpret_cast<unsigned int>(pixels);
    const unsigned int physical = (((address >> 20) + 512) & 0x1000) + (address & 0x1FFFFFFF);
    const unsigned int first = physical & ~4095u;
    *++commands = 2609;
    *++commands = 0x03000000;
    *++commands = 68143;
    *++commands = ((physical + size + 4095) & ~4095u) - first;
    *++commands = first;
    *++commands = 0xC0043C00;
    *++commands = 3;
    *++commands = 2609;
    *++commands = 0;
    *++commands = 0x80000000;
    *++commands = 8;
    fields[12] = reinterpret_cast<unsigned int>(commands);
}
} // namespace

bool UploadDDS(const std::string &path, D3DBaseTexture *texture, unsigned char *pixels, unsigned int width,
               unsigned int height, const DeviceFunctions &backend)
{
    if (path.empty() || !texture || !pixels || width != WIDTH || height != HEIGHT || !backend.device ||
        !*backend.device || !backend.sync || !backend.waitIdle || (!backend.invalidate && !backend.reserve))
        return false;
    const unsigned int format = texture->Format.DataFormat;
    if (format != GPUTEXTUREFORMAT_DXT1)
        return false;
    const unsigned int pitch = texture->Format.Pitch;
    const unsigned int tiledSize = xenos_texture::CalculateTiledLevelSize(width, height, 0, format, pitch);
    unsigned char *destination = xenos_texture::GetTextureBase(texture, pixels);
    if (!tiledSize || !destination)
        return false;

    // The only transient buffer is the file itself (128 KB of DXT1 plus the
    // header). It comes from physical memory because titles such as IW4 TU6
    // leave too little process heap, and a std::bad_alloc there is fatal.
    struct FileBuffer
    {
        unsigned char *data;
        ~FileBuffer()
        {
            if (data)
                XPhysicalFree(data);
        }
    } buffer = {static_cast<unsigned char *>(XPhysicalAlloc(FILE_SIZE, MAXULONG_PTR, 0, PAGE_READWRITE))};
    if (!buffer.data)
        return false;

    HANDLE file = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    DWORD high = 0, read = 0;
    const DWORD size = GetFileSize(file, &high);
    const bool valid = !high && size == FILE_SIZE && ReadFile(file, buffer.data, size, &read, nullptr) && read == size;
    CloseHandle(file);
    const unsigned char *source = nullptr;
    if (!valid || !ReadDDS(buffer.data, FILE_SIZE, &source, nullptr))
        return false;

    // Swap the pixels in place; ReadDDS returned a view into the buffer.
    unsigned char *linear = buffer.data + (source - buffer.data);
    xenos_texture::ApplyGpuEndian(linear, PIXEL_SIZE, static_cast<GPUENDIAN>(texture->Format.Endian));

    // Tiling permutes blocks, so it cannot run in place. Write straight into
    // the texture instead of a second buffer, once the GPU has stopped reading it.
    backend.sync();
    backend.waitIdle(*backend.device);
    if (!xenos_texture::TileTextureLevel(width, height, 0, format, pitch, destination, tiledSize, linear, PIXEL_SIZE,
                                         xenos_texture::CalculateLinearRowPitch(width, 0, format)))
        return false;

    // Texture memory is cached on some titles (IW3 TU4) and write-combined on
    // others. Write back any cached lines before the GPU's copy is invalidated;
    // the flush does nothing for memory that is not cached.
    for (size_t offset = 0; offset < tiledSize; offset += 128)
        __dcbf(0, destination + offset);
    __sync();
    if (backend.invalidate)
        backend.invalidate(*backend.device, destination, tiledSize);
    else
        InvalidateIW3(*backend.device, destination, tiledSize, backend.reserve);
    return true;
}
} // namespace preview
} // namespace image
