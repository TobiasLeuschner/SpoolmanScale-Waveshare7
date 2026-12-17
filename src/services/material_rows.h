#pragma once

#include <stddef.h>

// ============================================================
//  MATERIAL ROWS
//
//  The rows of the material lists in the link flow: each distinct
//  material of a vendor once, with the number of spools behind it.
//  A row holds the full name ("PETG") or the first few characters
//  of it ("PET"), which groups PETG, PET-CF and PETG-HF into one row
//  when a vendor has too many materials for one screen.
// ============================================================

#define MATERIAL_ROWS_MAX  20   // rows, the room of one list
#define MATERIAL_ROW_LEN   32   // bytes of a row's name, terminator included

struct MaterialRows {
  char name[MATERIAL_ROWS_MAX][MATERIAL_ROW_LEN];
  int  count[MATERIAL_ROWS_MAX];
  int  n;          // rows filled
  int  cap;        // rows allowed, at most MATERIAL_ROWS_MAX
  bool overflow;   // a material was left out because all rows were taken
};

// Empties the rows; cap is cut to MATERIAL_ROWS_MAX.
void materialRowsBegin(MaterialRows* r, int cap);

// Counts one spool of this material. key_len cuts the name to that many
// bytes, never through a UTF-8 character; 0 keeps the whole name. Names
// compare without case. An empty material is not counted.
void materialRowsAdd(MaterialRows* r, const char* material, size_t key_len);
