# nikel gralloc handle contract (composer ↔ allocator/mapper)

The composer reads client-target geometry directly from the gralloc
`native_handle_t`; it does not call a mapper.  The allocator/mapper must build
handles in this layout so the composer can present them to `/dev/fb0`.

## Layout

```
numFds = 1
data[0] = dma-buf fd (mmap-able PROT_READ; DMA_BUF_IOCTL_SYNC used if supported)

ints[0]  = magic        0x314c4b4e  ('NKL1')
ints[1]  = version      1
ints[2]  = width        pixels
ints[3]  = height       pixels
ints[4]  = format       Android PixelFormat; composer accepts RGBA_8888=1,
                        RGBX_8888=2
ints[5]  = stride_px    pixels per row (>= width)
ints[6]  = usage_lo
ints[7]  = usage_hi
ints[8]  = size         bytes
ints[9]  = id
ints[10] = layer_count
```

`numInts` must be at least 6 for the composer to use the exact geometry; the
fields after `stride_px` are currently ignored by the composer but should be
filled for the mapper and for future use.

The composer calculates `stride_bytes = stride_px * 4`, maps
`stride_bytes * height`, and copies `min(width, fb_width) x
min(height, fb_height)` rows into fb0 with R/B swapped.

## Fallback

If `ints[0] != 0x314c4b4e` (foreign handle), the composer assumes:

```
width  = fb0 width  (1080)
height = fb0 height (1920)
format = RGBA_8888
stride = width * 4  (4320 bytes)
```

That can produce a skewed image when the real stride is aligned to 1088
pixels.  The `NKL1` contract avoids this.

## Constants

```c
#define NIKEL_GRALLOC_MAGIC 0x314c4b4e
#define NIKEL_GRALLOC_VERSION 1

enum {
    NIKEL_HANDLE_MAGIC = 0,
    NIKEL_HANDLE_VERSION = 1,
    NIKEL_HANDLE_WIDTH = 2,
    NIKEL_HANDLE_HEIGHT = 3,
    NIKEL_HANDLE_FORMAT = 4,
    NIKEL_HANDLE_STRIDE_PX = 5,
    NIKEL_HANDLE_USAGE_LO = 6,
    NIKEL_HANDLE_USAGE_HI = 7,
    NIKEL_HANDLE_SIZE = 8,
    NIKEL_HANDLE_ID = 9,
    NIKEL_HANDLE_LAYER_COUNT = 10,
};
```

## Allocator/mapper requirements used by the composer

- `allocate2()` returns a dmabuf fd for `/dev/dma_heap/system` (or
  `system-uncached`) with the handle above; `AllocationResult.stride` is in
  pixels and must match `ints[5]`.
- `lock()/unlock()` are not used by the composer, but `freeBuffer()` must not
  close a handle that the composer has already dup()ed.
- Client targets may be RGBA_8888 or RGBX_8888.  Other formats are rejected by
  the composer (`EX_UNSUPPORTED`) until a conversion is added.
- The dmabuf must support `mmap(PROT_READ)`; `DMA_BUF_IOCTL_SYNC` is optional.
