#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <xsdk/log.h>

enum {
  ZLB_MAX_BITS = 15,
  ZLB_MAX_LIT_CODES = 288,
  ZLB_MAX_DIST_CODES = 32,
  ZLB_MAX_CODELEN_CODES = 19,
};

typedef struct {
  const uint8_t* data;
  size_t size;
  size_t bit;
  int saturated;
} ZlbBits;

typedef struct {
  uint16_t count[ZLB_MAX_BITS + 1];
  uint16_t first[ZLB_MAX_BITS + 1];
  uint16_t offset[ZLB_MAX_BITS + 1];
  uint16_t symbols[ZLB_MAX_LIT_CODES];
  uint8_t maxBits;
} ZlbHuffman;

static const uint8_t sCodeLengthOrder[ZLB_MAX_CODELEN_CODES] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
static const uint16_t sLengthBase[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t sLengthExtra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t sDistanceBase[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t sDistanceExtra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

static int zlbReadBits(ZlbBits* bits, unsigned count, uint32_t* value) {
  uint32_t result = 0;
  if (bits->size > SIZE_MAX / 8) return 0;
  const size_t totalBits = bits->size * 8;
  if (count > 24 || bits->bit > totalBits || count > totalBits - bits->bit) return 0;
  for (unsigned i = 0; i < count; i++) {
    result |= (uint32_t)((bits->data[bits->bit >> 3] >> (bits->bit & 7)) & 1u) << i;
    bits->bit++;
  }
  *value = result;
  return 1;
}

static int zlbBuildHuffman(ZlbHuffman* tree, const uint8_t* lengths, unsigned symbols, unsigned maxBits) {
  unsigned code = 0;
  unsigned offset = 0;
  memset(tree, 0, sizeof(*tree));
  for (unsigned symbol = 0; symbol < symbols; symbol++) {
    if (lengths[symbol] > maxBits) return 0;
    if (lengths[symbol]) tree->count[lengths[symbol]]++;
  }
  for (unsigned length = 1; length <= maxBits; length++) {
    code = (code + tree->count[length - 1]) << 1;
    if (code + tree->count[length] > (1u << length)) return 0;
    tree->first[length] = (uint16_t)code;
    tree->offset[length] = (uint16_t)offset;
    offset += tree->count[length];
    if (tree->count[length]) tree->maxBits = (uint8_t)length;
  }
  if (offset == 0) return 0;
  offset = 0;
  for (unsigned length = 1; length <= maxBits; length++) {
    for (unsigned symbol = 0; symbol < symbols; symbol++) {
      if (lengths[symbol] == length) tree->symbols[offset++] = (uint16_t)symbol;
    }
  }
  return 1;
}

static int zlbDecodeSymbol(ZlbBits* bits, const ZlbHuffman* tree, uint32_t* symbol) {
  uint32_t code = 0;
  for (unsigned length = 1; length <= tree->maxBits; length++) {
    uint32_t bit;
    if (!zlbReadBits(bits, 1, &bit)) return 0;
    code = (code << 1) | bit;
    if (code >= tree->first[length] && code - tree->first[length] < tree->count[length]) {
      *symbol = tree->symbols[tree->offset[length] + code - tree->first[length]];
      return 1;
    }
  }
  return 0;
}

static int zlbBuildFixed(ZlbHuffman* literal, ZlbHuffman* distance) {
  uint8_t literalLengths[ZLB_MAX_LIT_CODES];
  uint8_t distanceLengths[ZLB_MAX_DIST_CODES];
  for (unsigned symbol = 0; symbol <= 143; symbol++) literalLengths[symbol] = 8;
  for (unsigned symbol = 144; symbol <= 255; symbol++) literalLengths[symbol] = 9;
  for (unsigned symbol = 256; symbol <= 279; symbol++) literalLengths[symbol] = 7;
  for (unsigned symbol = 280; symbol < ZLB_MAX_LIT_CODES; symbol++) literalLengths[symbol] = 8;
  memset(distanceLengths, 5, sizeof(distanceLengths));
  return zlbBuildHuffman(literal, literalLengths, ZLB_MAX_LIT_CODES, ZLB_MAX_BITS) &&
         zlbBuildHuffman(distance, distanceLengths, ZLB_MAX_DIST_CODES, ZLB_MAX_BITS);
}

static int zlbBuildDynamic(ZlbBits* bits, ZlbHuffman* literal, ZlbHuffman* distance) {
  uint8_t codeLengths[ZLB_MAX_CODELEN_CODES] = {0};
  uint8_t lengths[ZLB_MAX_LIT_CODES + ZLB_MAX_DIST_CODES];
  ZlbHuffman codeTree;
  uint32_t value;
  unsigned literalCount;
  unsigned distanceCount;
  unsigned codeLengthCount;
  unsigned total;
  if (!zlbReadBits(bits, 5, &value)) return 0;
  literalCount = value + 257;
  if (!zlbReadBits(bits, 5, &value)) return 0;
  distanceCount = value + 1;
  if (!zlbReadBits(bits, 4, &value)) return 0;
  codeLengthCount = value + 4;
  if (literalCount > 286 || distanceCount > ZLB_MAX_DIST_CODES) return 0;
  for (unsigned i = 0; i < codeLengthCount; i++) {
    if (!zlbReadBits(bits, 3, &value)) return 0;
    codeLengths[sCodeLengthOrder[i]] = (uint8_t)value;
  }
  if (!zlbBuildHuffman(&codeTree, codeLengths, ZLB_MAX_CODELEN_CODES, 7)) return 0;
  total = literalCount + distanceCount;
  for (unsigned i = 0; i < total;) {
    uint32_t symbol;
    if (!zlbDecodeSymbol(bits, &codeTree, &symbol)) return 0;
    if (symbol <= 15) {
      lengths[i++] = (uint8_t)symbol;
    } else if (symbol == 16) {
      unsigned repeat;
      if (i == 0 || !zlbReadBits(bits, 2, &value)) return 0;
      repeat = value + 3;
      if (repeat > total - i) return 0;
      memset(lengths + i, lengths[i - 1], repeat);
      i += repeat;
    } else if (symbol == 17 || symbol == 18) {
      unsigned repeat;
      const unsigned extra = symbol == 17 ? 3 : 7;
      const unsigned base = symbol == 17 ? 3 : 11;
      if (!zlbReadBits(bits, extra, &value)) return 0;
      repeat = value + base;
      if (repeat > total - i) return 0;
      memset(lengths + i, 0, repeat);
      i += repeat;
    } else {
      return 0;
    }
  }
  if (!lengths[256] || !zlbBuildHuffman(literal, lengths, literalCount, ZLB_MAX_BITS)) return 0;
  if (distanceCount == 1 && lengths[literalCount] == 0) {
    memset(distance, 0, sizeof(*distance));
    return 1;
  }
  return zlbBuildHuffman(distance, lengths + literalCount, distanceCount, ZLB_MAX_BITS);
}

static int zlbInflateBlock(ZlbBits* bits, const ZlbHuffman* literal, const ZlbHuffman* distance,
                           uint8_t* output, size_t capacity, size_t* outputSize) {
  for (;;) {
    uint32_t symbol;
    if (!zlbDecodeSymbol(bits, literal, &symbol)) return 0;
    if (symbol < 256) {
      if (*outputSize >= capacity) {
        bits->saturated = 1;
        return 1;
      }
      output[(*outputSize)++] = (uint8_t)symbol;
      continue;
    }
    if (symbol == 256) return 1;
    if (symbol < 257 || symbol > 285) return 0;
    const unsigned lengthIndex = symbol - 257;
    uint32_t extra;
    size_t length = sLengthBase[lengthIndex];
    if (!zlbReadBits(bits, sLengthExtra[lengthIndex], &extra)) return 0;
    length += extra;
    if (!zlbDecodeSymbol(bits, distance, &symbol) || symbol >= 30) return 0;
    size_t back = sDistanceBase[symbol];
    if (!zlbReadBits(bits, sDistanceExtra[symbol], &extra)) return 0;
    back += extra;
    if (!back || back > *outputSize) return 0;
    {
      const size_t room = capacity - *outputSize;
      const size_t copy = length < room ? length : room;
      for (size_t i = 0; i < copy; i++) {
        output[*outputSize] = output[*outputSize - back];
        (*outputSize)++;
      }
      if (copy < length) {
        bits->saturated = 1;
        return 1;
      }
    }
  }
}

static int zlbInflate(ZlbBits* bits, uint8_t* output, size_t capacity, size_t* outputSize) {
  uint32_t finalBlock = 0;
  *outputSize = 0;
  do {
    uint32_t type;
    if (!zlbReadBits(bits, 1, &finalBlock) || !zlbReadBits(bits, 2, &type)) return 0;
    if (type == 0) {
      uint32_t length;
      uint32_t inverse;
      bits->bit = (bits->bit + 7) & ~(size_t)7;
      if (!zlbReadBits(bits, 16, &length) || !zlbReadBits(bits, 16, &inverse) ||
          ((length ^ 0xffffu) & 0xffffu) != inverse || length > capacity - *outputSize) return 0;
      for (uint32_t i = 0; i < length; i++) {
        uint32_t byte;
        if (!zlbReadBits(bits, 8, &byte)) return 0;
        output[(*outputSize)++] = (uint8_t)byte;
      }
    } else if (type == 1 || type == 2) {
      ZlbHuffman literal;
      ZlbHuffman distance;
      const int valid = type == 1 ? zlbBuildFixed(&literal, &distance) : zlbBuildDynamic(bits, &literal, &distance);
      if (!valid || !zlbInflateBlock(bits, &literal, &distance, output, capacity, outputSize)) return 0;
      if (bits->saturated) return 1;
    } else {
      return 0;
    }
  } while (!finalBlock);
  return 1;
}

static uint32_t zlbAdler32(const uint8_t* data, size_t length) {
  uint32_t a = 1;
  uint32_t b = 0;
  for (size_t i = 0; i < length; i++) {
    a += data[i];
    if (a >= 65521) a -= 65521;
    b += a;
    if (b >= 65521) b %= 65521;
  }
  return (b << 16) | a;
}

int zlbDecompress(unsigned char* compressedData, int compressedSize, unsigned char* destination,
                  void* decompressedSize) {
  uint32_t capacity;
  size_t outputSize;
  uint32_t expectedAdler;
  ZlbBits bits;
  if (!decompressedSize) return 0;
  memcpy(&capacity, decompressedSize, sizeof(capacity));
  memcpy(decompressedSize, &(uint32_t){0}, sizeof(uint32_t));
  if (!compressedData || !destination || compressedSize < 6 || capacity > INT32_MAX) goto fail;
  if ((compressedData[0] & 0x0f) != 8 || (compressedData[0] >> 4) > 7 ||
      ((((uint32_t)compressedData[0] << 8) | compressedData[1]) % 31) != 0 || (compressedData[1] & 0x20)) {
    goto fail;
  }
  bits.data = compressedData + 2;
  bits.size = (size_t)compressedSize - 6;
  bits.bit = 0;
  bits.saturated = 0;
  if (!zlbInflate(&bits, destination, capacity, &outputSize)) goto fail;
  if (!bits.saturated) {
    const size_t adlerOffset = 2 + (bits.bit + 7) / 8;
    if (adlerOffset + 4 > (size_t)compressedSize) goto fail;
    expectedAdler = ((uint32_t)compressedData[adlerOffset] << 24) |
                    ((uint32_t)compressedData[adlerOffset + 1] << 16) |
                    ((uint32_t)compressedData[adlerOffset + 2] << 8) |
                    (uint32_t)compressedData[adlerOffset + 3];
    if (zlbAdler32(destination, outputSize) != expectedAdler || outputSize > INT32_MAX) goto fail;
  }
  capacity = (uint32_t)outputSize;
  memcpy(decompressedSize, &capacity, sizeof(capacity));
  return (int)outputSize;

fail:
  xsdk_log_write("zlb: invalid or oversized zlib stream (compressed=%d capacity=%u head=%02X%02X%02X%02X)",
                 compressedSize, (unsigned)capacity, compressedData ? compressedData[0] : 0,
                 compressedData && compressedSize > 1 ? compressedData[1] : 0,
                 compressedData && compressedSize > 2 ? compressedData[2] : 0,
                 compressedData && compressedSize > 3 ? compressedData[3] : 0);
  return 0;
}
