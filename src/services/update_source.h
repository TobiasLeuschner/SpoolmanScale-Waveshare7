#pragma once

#include <stddef.h>

// ============================================================
//  UPDATE SOURCE
//
//  Where a board looks for updates and where its source code is.
//  The WT32-SC01 Plus build comes from the original project. The
//  Waveshare ESP32-S3-Touch-LCD-7 build is an unofficial fork with
//  releases of its own: its updates, its release image and the
//  GitHub links on the scale and in the web interface point there,
//  so a device is never offered an image for another board.
//  GH_VERSION_URL is the version.json the daily check reads.
// ============================================================

#if defined(BOARD_WS_LCD7)
#define GH_REPO          "TobiasLeuschner/SpoolmanScale-Waveshare7"
// Straight from the repository: the fork has no GitHub Pages site, and one
// would serve a copy of the original project's page under the fork's name.
#define GH_VERSION_URL   "https://raw.githubusercontent.com/TobiasLeuschner/SpoolmanScale-Waveshare7/main/version.json"
#define GH_IMAGE_ASSET   "SpoolmanScale_ws-lcd7.bin"
#define BOARD_IMAGE_ID   "waveshare-s3-lcd7"
#else
#define GH_REPO          "Niko11111/SpoolmanScale"
#define GH_VERSION_URL   "https://niko11111.github.io/SpoolmanScale/version.json"
#define GH_IMAGE_ASSET   "SpoolmanScale.bin"
#define BOARD_IMAGE_ID   "wt32-sc01-plus"
#endif

// The repository page, for the GitHub link and its QR code.
#define GH_REPO_URL      "https://github.com/" GH_REPO
#define GH_REPO_DISPLAY  "github.com/" GH_REPO

// The board's name as the image carries it, on a line of its own:
// "SpoolmanScale-board:<BOARD_IMAGE_ID>\n". Firmware of other Waveshare forks
// accepts a browser upload only when the image holds the line for its board,
// so without it this firmware could not replace theirs over the web. Writes
// the name, without the prefix and the line end, into out.
void boardImageId(char* out, size_t out_size);
