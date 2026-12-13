#include <xsdk/log.h>

/* zlib is not part of the XSDK until it is ported; compressed assets stay unsupported. */
int zlbDecompress(unsigned char* compressedData, int compressedSize, unsigned char* destination,
                  void* decompressedSize) {
  (void)compressedData;
  (void)compressedSize;
  (void)destination;
  xsdk_log_write("zlb: decompression unavailable (zlib not ported)");
  if (decompressedSize != 0) {
    *(unsigned int*)decompressedSize = 0;
  }
  return 0;
}
