#include "services/update_source.h"

#include <string.h>

namespace {
// One literal, prefix, name and line end together, the way the scan of the
// other firmware reads it.
const char BOARD_IMAGE_LINE[] = "SpoolmanScale-board:" BOARD_IMAGE_ID "\n";
constexpr size_t BOARD_IMAGE_PREFIX_LEN = sizeof("SpoolmanScale-board:") - 1;
}  // namespace

void boardImageId(char* out, size_t out_size) {
  if (!out || out_size == 0) return;
  // Read through the array, so the whole line stays in the image.
  size_t n = strlen(BOARD_IMAGE_LINE) - BOARD_IMAGE_PREFIX_LEN - 1;
  if (n >= out_size) n = out_size - 1;
  memcpy(out, BOARD_IMAGE_LINE + BOARD_IMAGE_PREFIX_LEN, n);
  out[n] = '\0';
}
