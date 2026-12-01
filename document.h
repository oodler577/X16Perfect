#ifndef DOCUMENT_H
#define DOCUMENT_H

#include <stdbool.h>

typedef unsigned long Pos;

void doc_init(unsigned banks);
Pos doc_size(void);
unsigned char doc_at(Pos position);
unsigned doc_copy(Pos position, void *destination, unsigned count);
bool doc_insert(Pos position, const void *source, unsigned count);
bool doc_replace(Pos first, Pos last, const void *bytes, unsigned count);
void doc_delete(Pos first, Pos last);
void doc_clear(void);
bool doc_load(const char *name);
bool doc_insert_file(const char *name, Pos position);
typedef enum {
    DOC_SAVE_OK,
    DOC_SAVE_EXISTS,
    DOC_SAVE_FAILED
} DocSaveResult;

typedef enum {
    DOC_FORMAT_NATIVE,
    DOC_FORMAT_TEXT,
    DOC_FORMAT_WP42
} DocFormat;

DocSaveResult doc_save_as(const char *name, bool replace_existing, DocFormat format);
DocSaveResult doc_save(const char *name, bool replace_existing);
bool doc_copy_block(Pos first, Pos last);
bool doc_paste_block(Pos position, unsigned count);
unsigned doc_token(Pos position);
Pos doc_previous(Pos position);

extern bool doc_readonly;
extern bool doc_changed;
extern bool doc_recovery_pending;
bool doc_save_recovery(char *name);
extern const char *doc_error;

#endif
