#include "material_rows.h"

#include <string.h>
#include <strings.h>

#include "services/text_util.h"

void materialRowsBegin(MaterialRows* r, int cap) {
  memset(r, 0, sizeof(*r));
  r->cap = (cap < 0) ? 0 : (cap > MATERIAL_ROWS_MAX ? MATERIAL_ROWS_MAX : cap);
}

void materialRowsAdd(MaterialRows* r, const char* material, size_t key_len) {
  if (!material || !material[0]) return;
  char key[MATERIAL_ROW_LEN];
  utf8Cut(material, key_len > 0 ? key_len : sizeof(key) - 1, key, sizeof(key));
  for (int j = 0; j < r->n; j++) {
    if (strcasecmp(r->name[j], key) == 0) { r->count[j]++; return; }
  }
  if (r->n >= r->cap) { r->overflow = true; return; }
  memcpy(r->name[r->n], key, sizeof(key));
  r->count[r->n++] = 1;
}
