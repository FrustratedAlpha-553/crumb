
#ifndef ASM_LEXER_H_
#define ASM_LEXER_H_

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdarg.h>

#include <ctype.h>
#include <string.h>
#include <assert.h>

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#ifndef ASM_LEXER_STRING_CAPACITY
#define ASM_LEXER_STRING_CAPACITY 256
#endif

typedef uint16_t u16;

typedef enum {
  TOKEN_INSTRUCTION_KINDS,
  TOKEN_DIRECTIVE_KINDS,
  TOKEN_REGISTER_KINDS,
  TOKEN_SYMBOL_KINDS,
  TOKEN_NUMBER_KINDS,
  TOKEN_DOLLAR_KINDS,
  TOKEN_COMMA_KINDS,
  TOKEN_LBRCK_KINDS,
  TOKEN_RBRCK_KINDS,
  TOKEN_DDOT_KINDS,
  TOKEN_LABLE_KINDS,
  TOKEN_STRING_KINDS,
  TOKEN_INVALID_KINDS,
  TOKEN_COUNT_KINDS,
} AssemblerTokenKind;

typedef struct {
  const char *filename;
  size_t line;
  size_t column;
} AssemblerLocation;

typedef struct _assembler_token_t {
  AssemblerLocation location;
  const char *start;
  const char *end;
  size_t length;
  uint64_t kind;
  struct _assembler_token_t *next;
} AssemblerToken;

typedef struct {
  char *data;
  size_t count;
  size_t capacity;
} AssemblerStringBuffer;


#define ASM_MAX_LABLE_CAP 32
#define ASM_MAX_STR_CAP 64

typedef struct __symbol_table {
  struct __symbol_table *next;
  char lable[ASM_MAX_LABLE_CAP];
  u16 address;
} AssemblerSymbolTable;

typedef struct {
  u16 start;
  u16 size;
} AssemblerStringPoint;

typedef struct {
  const char *filepath;
  char *source_code;

  size_t position;
  size_t line;
  size_t column;
  size_t source_size;

  AssemblerToken *token_head;

  const char **mnemonics;
  size_t mnemonics_count;

  const char **registers;
  size_t registers_count;

  const char **directives;
  size_t directives_count;

  void (*error_handler)(AssemblerLocation, const char *, const char *, ...);
} AssemblerLexer;

#define AssemblerLocation_Args(loc) (loc).filename, (loc).line, (loc).column
#define ARRAY_SIZE(s) (sizeof(s) / sizeof((s)[0]))


#define Fmt "%.*s"
#define Arg(S) (int) (S).count, (S).data

//   printf("Name: "Fmt"\n", Arg(s));


#define assembler_buffer_append(buffer, items, item_count)                     \
  do {									       \
    if ((buffer)->count + (item_count) > (buffer)->capacity) {                 \
      if ((buffer)->capacity == 0) {                                           \
        (buffer)->capacity = ASM_LEXER_STRING_CAPACITY;                        \
      }                                                                        \
      while ((buffer)->count + (item_count) > (buffer)->capacity) {            \
        (buffer)->capacity *= 2;                                               \
      }                                                                        \
      (buffer)->data = (char *)realloc((buffer)->data, (buffer)->capacity);    \
      assert((buffer)->data && "reallocation failed");                         \
    }                                                                          \
    memcpy((buffer)->data + (buffer)->count, (items), (item_count));           \
    (buffer)->count += (item_count);                                           \
  } while (0)								       \

#ifndef FNAME_CAPACITY
#define FNAME_CAPACITY 32
#endif

typedef struct {
  int file_descriptor;
  const char *filename;
} AssemblerFileContext;

static int assembler_file_open(const char *);
static AssemblerFileContext assembler_file_context_create(const char *);

AssemblerLexer assembler_lexer_new(const char *filepath,
                                   const char **mnemonics,
                                   size_t mnemonics_count,
                                   const char **registers,
                                   size_t registers_count,
                                   const char **directives,
                                   size_t directives_count
				   );

void assembler_lexer_free(AssemblerLexer *lexer);
void assembler_lexer_tokenize(AssemblerLexer *lexer);
AssemblerToken *assembler_lexer_next_token(AssemblerLexer *lexer);

void assembler_emit_token(AssemblerLexer *lexer, const char *start,
                          const char *end, uint64_t kind);

AssemblerToken *assembler_token_create(AssemblerLexer *lexer, const char *start, const char *end, uint64_t kind);
AssemblerToken *assembler_token_pop(AssemblerLexer *lexer);
AssemblerToken *assembler_token_free_all(AssemblerLexer *lexer);

AssemblerSymbolTable *assembler_symbol_table_lookup(char *);
AssemblerSymbolTable *assembler_symbol_table_add(char *, u16);

bool assembler_tokens_equal(AssemblerToken *a, AssemblerToken *b);

void assembler_load_source(AssemblerLexer *lexer, AssemblerFileContext *file_ctx, const char *filename);
bool assembler_advance(AssemblerLexer *lexer);
void assembler_skip_newlines(AssemblerLexer *lexer);

AssemblerLocation assembler_get_location(AssemblerLexer *lexer);

bool assembler_is_identifier_char(char c);
bool assembler_is_numeric_string(const char *str);
bool assembler_is_hex_string(const char *str);
bool assembler_is_binary_string(const char *str);
bool assembler_is_register(const char *str, size_t len);
bool assembler_is_mnemonic_binary(const char *str, size_t len);
bool assembler_is_mnemonic_unary(const char *str, size_t len);
bool assembler_is_mnemonic(const char *str, size_t len);

void assembler_default_error(AssemblerLocation loc, const char *prefix, const char *fmt, ...);
void assembler_silent_error(AssemblerLocation loc, const char *prefix, const char *fmt, ...);
void assembler_override_error_handler(AssemblerLexer *lexer, void (*handler)(AssemblerLocation, const char *, const char *, ...));

#endif
