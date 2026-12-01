

#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <time.h>


#include "../include/cpu.h"
#include "vassembler.h"

typedef uint64_t u64;
typedef uint16_t u16;
typedef int16_t  i16;

typedef uint8_t u8;
typedef int8_t  i8;



ins_t instruction[0x20] = {
    {0x00, "nop"},

    {0x01, "mov"},
    {0x02, "ldr"},
    {0x03, "ld"},
    {0x04, "st"},

    {0x05, "push"},
    {0x06, "pop"},

    {0x07, "add"},
    {0x08, "sub"},
    {0x09, "mul"},
    {0x0a, "div"},

    {0x0b, "inc"},
    {0x0c, "dec"},

    {0x0d, "and"},
    {0x0e, "or"},
    {0x0f, "xor"},

    {0x10, "not"},
    {0x11, "shl"},
    {0x12, "shr"},

    {0x13, "cmp"},

    {0x14, "jmp"},

    {0x15, "jz"},  // equal / zero ;zf = 1
    {0x16, "jnz"}, // not equal / not zero ;zf = 0

    {0x17, "jb"},  // below / neither above nor equal ;cf = 1
    {0x18, "jnb"}, // not below / above or equal ;cf = 0

    {0x19, "jl"}, // less than / neither greater nor equal ;(sf ^ of) = 1

    {0x1a, "jnl"}, // greater or equal / not less than ;(sf ^ of) = 0
    {0x1b, "jg"},  // greater / neither less nor equal ;((sf ^ of) | zf) = 0


    {0x1c, "call"},

    {0x1d, "ret"},


    {0x1e, "syscall"},

    {0x1f, "hlt"},
	
};




bool assembler_is_identifier_char(char c) {
	return isalpha(c) || c == '_' || c == '.' || c == ':' || c == '$';
}

bool assembler_is_numeric_string(const char *str) {
  size_t len = strlen(str);
  if (len == 0) return false;
  if (len == 1) return isdigit(*str);

  for (size_t i = 0; i < len; ++i) {
    if (!isdigit(str[i]))
      return false;
  }
  return true;
}

bool assembler_is_hex_string(const char *str) {
  size_t len = strlen(str);
  if (len < 3) return false;
  if (str[0] != '0' || (str[1] != 'x' && str[1] != 'X')) return false;
  
  for (size_t i = 2; i < len; ++i) {
    if (!isxdigit(str[i]))
      return false;
  }
  return true;
}

bool assembler_is_binary_string(const char *str) {
  size_t len = strlen(str);
  if (len < 2) return false;
  if (str[0] != '0' || (str[1] != 'b' && str[1] != 'B')) return false;
  
  for (size_t i = 2; i < len; ++i) {
    if (str[i] != '0' && str[i] != '1')
      return false;
  }
  return true;
}

bool assembler_is_register(const char *str, size_t len) {
  (void)len;
  const char *regs[] = {
    "r0", "r1", "r2", "r3",
    "r4", "r5", "r6", "r7",
  };
  
  for (size_t i = 0; i < ARRAY_SIZE(regs); ++i) {
    if (strcmp(regs[i], str) == 0)
      return true;
  }
  return false;
}

bool assembler_is_mnemonic(const char *str, size_t len) {
  (void)len;
  const char *mnemonics[] = {
    "nop",
    "mov","ldr","ld","st",
    "push","pop",
    "add","sub","mul","div",
    "inc","dec",
    "and","or","xor","not",
    "shl","shr",
    "cmp",
    "jmp","jz","jnz","jb","jnb","jl","jnl","jg",
    "call","ret","syscall","hlt",
  };
  
  for (size_t i = 0; i < ARRAY_SIZE(mnemonics); ++i) {
    if (strcmp(mnemonics[i], str) == 0)
      return true;
  }
  return false;
}

bool assembler_is_mnemonic_binary(const char *str, size_t len) {
  (void)len;
  const char *mnemonics[] = {
    "mov","ldr","ld","st",
    "add","sub","mul","div",
    "and","or","xor","not",
    "shl","shr",
    "cmp",    
  };
  
  for (size_t i = 0; i < ARRAY_SIZE(mnemonics); ++i) {
    if (strcmp(mnemonics[i], str) == 0)
      return true;
  }
  return false;
}

bool assembler_is_mnemonic_unary(const char *str, size_t len) {
  (void)len;
  const char *mnemonics[] = {
    "push","pop",
    "inc","dec",
    "jmp","jz","jnz","jb","jnb","jl","jnl","jg",
  };
  
  for (size_t i = 0; i < ARRAY_SIZE(mnemonics); ++i) {
    if (strcmp(mnemonics[i], str) == 0)
      return true;
  }
  return false;
}

void assembler_skip_newlines(AssemblerLexer *lexer) {
  assert(lexer && "assembler_skip_newlines: null lexer");
  while (lexer->position < lexer->source_size && lexer->source_code[lexer->position] == '\n') {
    lexer->position++;
    lexer->line++;
    lexer->column = 0;
  }
}

static bool assembler_is_label_name(const char *str) {
    if (str == NULL || *str == '\0') return false;
    if (!(isalpha((unsigned char)str[0]) || str[0] == '_' || str[0] == '.'))
        return false;
    for (size_t i = 1; str[i] != '\0'; ++i) {
        if (!(isalnum((unsigned char)str[i]) || str[i] == '_' || str[i] == '.'))
            return false;
    }
    return true;
}

static void assembler_tokenize_error(AssemblerLexer *lexer, size_t line,
                                     size_t column, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    AssemblerLocation loc = {
        .filename = lexer->filepath,
        .line = line,
        .column = column
    };
    fprintf(stderr, "%s:%zu:%zu: error: ", loc.filename, loc.line, loc.column);
    vfprintf(stderr, fmt, args);
    fputc('\n', stderr);
    va_end(args);
}

void assembler_lexer_tokenize(AssemblerLexer *lexer) {
    if (lexer == NULL) return;

    AssemblerFileContext file_ctx;
    assembler_load_source(lexer, &file_ctx, lexer->filepath);

    size_t pos = 0;
    size_t line = 1;
    size_t column = 1;

    while (pos < lexer->source_size) {
        char c = lexer->source_code[pos];

        if (c == ' ' || c == '\t' || c == '\r') {
            ++pos;
            ++column;
            continue;
        }

        if (c == '\n') {
            ++pos;
            ++line;
            column = 1;
            continue;
        }

        if (c == ';' || (c == '/' && pos + 1 < lexer->source_size &&
                          lexer->source_code[pos + 1] == '/')) {
            while (pos < lexer->source_size && lexer->source_code[pos] != '\n') {
                ++pos;
                ++column;
            }
            continue;
        }

        size_t token_line = line;
        size_t token_column = column;

        if (c == ',') {
            assembler_emit_token(lexer, lexer->source_code + pos,
                                 lexer->source_code + pos + 1, TOKEN_COMMA_KINDS);
            ++pos;
            ++column;
            continue;
        }

        if (c == '[') {
            assembler_emit_token(lexer, lexer->source_code + pos,
                                 lexer->source_code + pos + 1, TOKEN_LBRCK_KINDS);
            ++pos;
            ++column;
            continue;
        }

        if (c == ']') {
            assembler_emit_token(lexer, lexer->source_code + pos,
                                 lexer->source_code + pos + 1, TOKEN_RBRCK_KINDS);
            ++pos;
            ++column;
            continue;
        }
        if (c == '"') {
          size_t start_pos = pos;
          ++pos;
          ++column;
          while (pos < lexer->source_size || lexer->source_code[pos] != '"') {
            ++pos;
			++column;
          }
          size_t len = pos - start_pos;
          char *tmp = malloc(len);
		  
		  if (!tmp) {
			  assembler_tokenize_error(lexer, token_line, token_column,
									   "out of memory while tokenizing");
			  goto tokenize_fail;
		  }
		  memcpy(tmp, lexer->source_code + start_pos, len);
		  tmp[len] = '\0';
		  if (tmp[len - 1] != '"')
			  goto tokenize_fail;
		  assembler_emit_token(lexer, lexer->source_code + start_pos + 1,
                                 lexer->source_code + pos - 1, TOKEN_STRING_KINDS);
		  free(tmp);
		  continue;
        }
        if (c == '$') {
            size_t start_pos = pos;
            ++pos;
            ++column;
            while (pos < lexer->source_size &&
                   (isalnum((unsigned char)lexer->source_code[pos]) ||
                    lexer->source_code[pos] == '_')) {
                ++pos;
                ++column;
            }

            size_t len = pos - start_pos;
            char *tmp = malloc(len + 1);
            if (!tmp) {
                assembler_tokenize_error(lexer, token_line, token_column,
                                         "out of memory while tokenizing");
                goto tokenize_fail;
            }
            memcpy(tmp, lexer->source_code + start_pos, len);
            tmp[len] = '\0';

            const char *number = tmp + 1;
            if (*number == '\0' ||
                !(assembler_is_numeric_string(number) ||
                  assembler_is_hex_string(number) ||
                  assembler_is_binary_string(number))) {
                assembler_tokenize_error(lexer, token_line, token_column,
                                         "invalid numeric literal '%s'", tmp);
                free(tmp);
                goto tokenize_fail;
            }

            assembler_emit_token(lexer, lexer->source_code + start_pos,
                                 lexer->source_code + pos, TOKEN_NUMBER_KINDS);
            free(tmp);
            continue;
        }

        if (isalpha((unsigned char)c) || c == '_' || c == '.') {
            size_t start_pos = pos;
            while (pos < lexer->source_size) {
                char x = lexer->source_code[pos];
                if (!(isalnum((unsigned char)x) || x == '_' || x == '.')) break;
                ++pos;
                ++column;
            }

            bool label = (pos < lexer->source_size && lexer->source_code[pos] == ':');
            size_t name_len = pos - start_pos;

            char *tmp = malloc(name_len + 1);
            if (!tmp) {
                assembler_tokenize_error(lexer, token_line, token_column,
                                         "out of memory while tokenizing");
                goto tokenize_fail;
            }
            memcpy(tmp, lexer->source_code + start_pos, name_len);
            tmp[name_len] = '\0';

            if (label) {
                ++pos;
                ++column;
                if (!assembler_is_label_name(tmp)) {
                    assembler_tokenize_error(lexer, token_line, token_column,
                                             "invalid label '%s'", tmp);
                    free(tmp);
                    goto tokenize_fail;
                }
                assembler_emit_token(lexer, lexer->source_code + start_pos,
                                     lexer->source_code + pos, TOKEN_LABLE_KINDS);
                free(tmp);
                continue;
            }

            if (assembler_is_register(tmp, name_len)) {
                assembler_emit_token(lexer, lexer->source_code + start_pos,
                                     lexer->source_code + pos, TOKEN_REGISTER_KINDS);
            } else if (assembler_is_mnemonic(tmp, name_len)) {
                assembler_emit_token(lexer, lexer->source_code + start_pos,
                                     lexer->source_code + pos, TOKEN_INSTRUCTION_KINDS);
            } else if (assembler_is_label_name(tmp)) {
                assembler_emit_token(lexer, lexer->source_code + start_pos,
                                     lexer->source_code + pos, TOKEN_SYMBOL_KINDS);
            } else {
                assembler_tokenize_error(lexer, token_line, token_column,
                                         "invalid token '%s'", tmp);
                free(tmp);
                goto tokenize_fail;
            }
            free(tmp);
            continue;
        }

        assembler_tokenize_error(lexer, token_line, token_column,
                                 "unexpected character '%c'", c);
        goto tokenize_fail;
    }

    close(file_ctx.file_descriptor);
    return;

tokenize_fail:
    close(file_ctx.file_descriptor);
    free(lexer->source_code);
    lexer->source_code = NULL;
    exit(EXIT_FAILURE);
}

bool assembler_advance(AssemblerLexer *lexer) {
	if (lexer->position < lexer->source_size) {
		char c = lexer->source_code[lexer->position];
		lexer->position++;
		if (c == '\n') {
			lexer->line++;
			lexer->column = 0;
		}
		return true;
	}
	return false;
}

static int assembler_file_open(const char *filename) {
  if (!filename || strlen(filename) >= FNAME_CAPACITY) return -1;
  return open(filename, O_RDONLY);
}

static AssemblerFileContext assembler_file_context_create(const char *filename) {
  return (AssemblerFileContext){ .file_descriptor = -1, .filename = filename };
}

#define ASM_HASH_SIZE 256

AssemblerSymbolTable *hashtab[ASM_HASH_SIZE] = {NULL};
AssemblerStringPoint splist[ASM_MAX_STR_CAP] = {0};

static inline u16 assembler_symbol_table_hash(char *s) {
  u16 hashval;
  for (hashval = 0; *s != '\0'; s++)
	  hashval = *s + (ASM_MAX_LABLE_CAP - 1) * hashval;
  return hashval % ASM_HASH_SIZE;
}

AssemblerSymbolTable *assembler_symbol_table_lookup(char *s) {
  AssemblerSymbolTable *ip;
  for (ip = hashtab[assembler_symbol_table_hash(s)]; ip != NULL;
       ip = ip->next) {
    if (strcmp(s, ip->lable) == 0)
		return ip;
  }
  return NULL;
}

AssemblerSymbolTable *assembler_symbol_table_add(char *s, u16 address) {
  if (!s) return NULL;

  size_t len = strlen(s);
  if (len == 0 || len >= ASM_MAX_LABLE_CAP) return NULL;

  AssemblerSymbolTable *ip = assembler_symbol_table_lookup(s);
  if (ip != NULL) return NULL; 

  ip = calloc(1, sizeof(*ip));
  if (!ip) return NULL;

  memcpy(ip->lable, s, len);
  ip->lable[len] = '\0';

  u16 hashval = assembler_symbol_table_hash(s);
  ip->address = address;
  ip->next = hashtab[hashval];
  hashtab[hashval] = ip;
  return ip;
}

void assembler_load_source(AssemblerLexer *lexer, AssemblerFileContext *file_ctx, const char *filename) {
  if (!lexer || !file_ctx || !filename) {
    fprintf(stderr, "assembler: invalid source context\n");
    exit(EXIT_FAILURE);
  }

  *file_ctx = assembler_file_context_create(filename);
  file_ctx->file_descriptor = assembler_file_open(filename);
  if (file_ctx->file_descriptor < 0) {
    fprintf(stderr, "%s: error: cannot open source file\n", filename);
    exit(EXIT_FAILURE);
  }

  struct stat st;
  if (fstat(file_ctx->file_descriptor, &st) < 0) {
    fprintf(stderr, "%s: error: cannot stat source file\n", filename);
    close(file_ctx->file_descriptor);
    exit(EXIT_FAILURE);
  }

  if (st.st_size < 0) {
    fprintf(stderr, "%s: error: invalid source size\n", filename);
    close(file_ctx->file_descriptor);
    exit(EXIT_FAILURE);
  }

  size_t file_size = (size_t)st.st_size;
  lexer->source_code = malloc(file_size + 1);
  if (!lexer->source_code) {
    fprintf(stderr, "%s: error: out of memory while loading source\n", filename);
    close(file_ctx->file_descriptor);
    exit(EXIT_FAILURE);
  }

  size_t total = 0;
  while (total < file_size) {
    ssize_t n = read(file_ctx->file_descriptor,
                     lexer->source_code + total,
                     file_size - total);
    if (n <= 0) {
      fprintf(stderr, "%s: error: failed to read source file\n", filename);
      free(lexer->source_code);
      lexer->source_code = NULL;
      close(file_ctx->file_descriptor);
      exit(EXIT_FAILURE);
    }
    total += (size_t)n;
  }

  lexer->source_code[file_size] = '\0';
  lexer->source_size = file_size;
}

void assembler_emit_token(AssemblerLexer *lexer, const char *start, const char *end, uint64_t kind) {
  AssemblerToken *token = assembler_token_create(lexer, start, end, kind);
  if (!token) {
    fprintf(stderr, "%s: error: out of memory while creating token\n", lexer->filepath);
    exit(EXIT_FAILURE);
  }
  token->next = lexer->token_head;
  lexer->token_head = token;
}

AssemblerToken *assembler_token_create(AssemblerLexer *lexer, const char *start,
                                           const char *end, uint64_t kind) {
  if (!lexer || !start || !end || end < start) return NULL;

  AssemblerToken *token = malloc(sizeof(*token));
  if (!token) return NULL;

  size_t line = 1;
  size_t column = 1;
  for (const char *p = lexer->source_code; p < start && p < lexer->source_code + lexer->source_size; ++p) {
    if (*p == '\n') {
      ++line;
      column = 1;
    } else {
      ++column;
    }
  }

  token->location = (AssemblerLocation){
    .filename = lexer->filepath,
    .line = line,
    .column = column
  };
  token->start = start;
  token->end = end;
  token->length = (size_t)(end - start);
  token->kind = kind;
  token->next = NULL;
  return token;
}

AssemblerToken *assembler_token_pop(AssemblerLexer *lexer) {
  if (!lexer || !lexer->token_head) return NULL;
  AssemblerToken *token = lexer->token_head;
  lexer->token_head = token->next;
  token->next = NULL;
  return token;
}

AssemblerToken *assembler_token_free_all(AssemblerLexer *lexer) {
  if (!lexer) return NULL;
  AssemblerToken *current = lexer->token_head;
  while (current) {
    AssemblerToken *next = current->next;
    free(current);
    current = next;
  }
  lexer->token_head = NULL;
  return NULL;
}

bool assembler_tokens_equal(AssemblerToken *a, AssemblerToken *b) {
  if (!a || !b) return false;
  if (a->kind != b->kind) return false;
  if (a->length != b->length) return false;
  return memcmp(a->start, b->start, a->length) == 0;
}

AssemblerLocation assembler_get_location(AssemblerLexer *lexer) {
  return (AssemblerLocation){ 
    .filename = lexer->filepath, 
    .line = lexer->line, 
    .column = lexer->column 
  };
}

void assembler_default_error(AssemblerLocation loc, const char *prefix, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  fprintf(stderr, "%s:%zu:%zu %s ", AssemblerLocation_Args(loc), prefix);
  vfprintf(stderr, fmt, args);
  fprintf(stderr, "\n");
  va_end(args);
}

void assembler_silent_error(AssemblerLocation loc, const char *prefix, const char *fmt, ...) {
  (void)loc; (void)prefix; (void)fmt;
}

void assembler_override_error_handler(AssemblerLexer *lexer, void (*handler)(AssemblerLocation, const char *, const char *, ...)) {
  assert(lexer && "assembler_override_error_handler: null lexer");
  lexer->error_handler = handler;
}

AssemblerLexer assembler_lexer_new(const char *filepath,
                                   const char **mnemonics,
                                   size_t mnemonics_count,
                                   const char **registers,
                                   size_t registers_count,
                                   const char **directives,
                                   size_t directives_count)
{
  return (AssemblerLexer){
    .filepath           = filepath,
    .source_code        = NULL,
    .position           = 0,
    .line               = 1,
    .column             = 0,
    .source_size        = 0,
    .token_head         = NULL,
    .mnemonics          = mnemonics,
    .mnemonics_count    = mnemonics_count,
    .registers          = registers,
    .registers_count    = registers_count,
    .directives         = directives,
    .directives_count   = directives_count,
    .error_handler      = assembler_default_error,
  };
}

void assembler_lexer_free(AssemblerLexer *lexer) {
  if (lexer->token_head) {
    assembler_token_free_all(lexer);
    lexer->token_head = NULL;
  }
  if (lexer->source_code) {
    free(lexer->source_code);
    lexer->source_code = NULL;
  }
  lexer->position = 0;
  lexer->line = 1;
  lexer->column = 0;
  lexer->source_size = 0;
}

AssemblerToken *assembler_lexer_next_token(AssemblerLexer *lexer) {
  if (!lexer->token_head) return NULL;
  return assembler_token_pop(lexer);
}


static inline u8 OpCodeSearchIns(ins_t *instruction,const char *s)
{
  if(s == NULL)
    return 0x20;
  for(u8 i = 0x0 ; i < 0x20 ; i++){
    if(strcmp(instruction[i].cmd,s) == 0)
      return instruction[i].opcode;
  }
  return 0x20;
}

const char *mnemonics_list[] = {
  "nop",
  "mov","ldr","ld","st",
  "push","pop",
  "add","sub","mul","div",
  "inc","dec",
  "and","or","xor","not",
  "shl","shr",
  "cmp","jmp", "jz", "jnz", "jb",
  "jnb", "jl", "jnl", "jg",
  "call","ret",
};

const char *registers_list[] = {
  "r0", "r1", "r2", "r3",
  "r4", "r5", "r6", "r7",
};

typedef struct {
  char *text;
  AssemblerTokenKind kind;
  AssemblerLocation location;
} AssemblerItem;

typedef struct {
  AssemblerItem *items;
  size_t count;
  size_t capacity;
} AssemblerItemList;

static void item_list_free(AssemblerItemList *list)
{
  if (!list) return;
  for (size_t i = 0; i < list->count; ++i)
    free(list->items[i].text);
  free(list->items);
  list->items = NULL;
  list->count = 0;
  list->capacity = 0;
}

static bool item_list_push(AssemblerItemList *list, const AssemblerToken *token)
{
  if (!list || !token) return false;
  if (list->count == list->capacity) {
    size_t new_capacity = list->capacity ? list->capacity * 2 : 64;
    AssemblerItem *new_items = realloc(list->items,
                                       new_capacity * sizeof(*new_items));
    if (!new_items) return false;
    list->items = new_items;
    list->capacity = new_capacity;
  }

  AssemblerItem *item = &list->items[list->count++];
  item->text = malloc(token->length + 1);
  if (!item->text) {
    --list->count;
    return false;
  }
  memcpy(item->text, token->start, token->length);
  item->text[token->length] = '\0';
  item->kind = (AssemblerTokenKind)token->kind;
  item->location = token->location;
  return true;
}

static bool is_no_operand_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "nop") == 0 ||
         strcmp(mnemonic, "ret") == 0 ||
         strcmp(mnemonic, "syscall") == 0 ||
         strcmp(mnemonic, "hlt") == 0;
}

static bool is_register_unary_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "push") == 0 ||
         strcmp(mnemonic, "pop") == 0 ||
         strcmp(mnemonic, "inc") == 0 ||
         strcmp(mnemonic, "dec") == 0;
}

static bool is_jump_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "jmp") == 0 ||
         strcmp(mnemonic, "jz") == 0 ||
         strcmp(mnemonic, "jnz") == 0 ||
         strcmp(mnemonic, "jb") == 0 ||
         strcmp(mnemonic, "jnb") == 0 ||
         strcmp(mnemonic, "jl") == 0 ||
         strcmp(mnemonic, "jnl") == 0 ||
         strcmp(mnemonic, "jg") == 0 ||
         strcmp(mnemonic, "call") == 0;
}

static bool is_memory_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "ldr") == 0 ||
         strcmp(mnemonic, "ld") == 0 ||
         strcmp(mnemonic, "st") == 0;
}

static bool is_binary_instruction(const char *mnemonic)
{
  return strcmp(mnemonic, "mov") == 0 ||
         strcmp(mnemonic, "ldr") == 0 ||
         strcmp(mnemonic, "ld") == 0 ||
         strcmp(mnemonic, "st") == 0 ||
         strcmp(mnemonic, "add") == 0 ||
         strcmp(mnemonic, "sub") == 0 ||
         strcmp(mnemonic, "mul") == 0 ||
         strcmp(mnemonic, "div") == 0 ||
         strcmp(mnemonic, "and") == 0 ||
         strcmp(mnemonic, "or") == 0 ||
         strcmp(mnemonic, "xor") == 0 ||
         strcmp(mnemonic, "not") == 0 ||
         strcmp(mnemonic, "shl") == 0 ||
         strcmp(mnemonic, "shr") == 0 ||
         strcmp(mnemonic, "cmp") == 0;
}

static int register_index(const char *name)
{
  if (!name) return -1;
  for (size_t i = 0; i < ARRAY_SIZE(registers_list); ++i)
    if (strcmp(name, registers_list[i]) == 0)
      return (int)i;
  return -1;
}

static bool parse_number(const char *text, u16 *value)
{
  if (!text || text[0] != '$' || !value) return false;

  const char *p = text + 1;
  if (*p == '\0') return false;

  char *end = NULL;
  unsigned long parsed = strtoul(p, &end, 0);
  if (end == p || *end != '\0' || parsed > 0xFFFFUL)
    return false;

  *value = (u16)parsed;
  return true;
}

static void assembler_report(const AssemblerItem *item, const char *fmt, ...)
{
  va_list args;
  va_start(args, fmt);
  fprintf(stderr, "%s:%zu:%zu: error: ",
          item->location.filename,
          item->location.line,
          item->location.column);
  vfprintf(stderr, fmt, args);
  fputc('\n', stderr);
  va_end(args);
}

static void assembler_free_symbol_table(void)
{
  for (size_t i = 0; i < ASM_HASH_SIZE; ++i) {
    AssemblerSymbolTable *entry = hashtab[i];
    while (entry) {
      AssemblerSymbolTable *next = entry->next;
      free(entry);
      entry = next;
    }
    hashtab[i] = NULL;
  }
}

static bool define_label(const AssemblerItem *item, u16 pc)
{
  char name[ASM_MAX_LABLE_CAP];
  size_t len = strlen(item->text);

  if (len == 0 || item->text[len - 1] != ':') {
    assembler_report(item, "invalid label '%s'", item->text);
    return false;
  }

  len -= 1; 
  if (len == 0 || len >= sizeof(name)) {
    assembler_report(item, "label is empty or too long");
    return false;
  }

  memcpy(name, item->text, len);
  name[len] = '\0';

  if (assembler_symbol_table_lookup(name)) {
    assembler_report(item, "duplicate label '%s'", name);
    return false;
  }

  if (!assembler_symbol_table_add(name, pc)) {
    assembler_report(item, "cannot add label '%s' to symbol table", name);
    return false;
  }
  return true;
}

static bool first_pass(const AssemblerItemList *items)
{
  u16 pc = PROGRAM_START_POINT;

  for (size_t i = 0; i < items->count; ) {
    const AssemblerItem *item = &items->items[i];

    if (item->kind == TOKEN_LABLE_KINDS) {
      if (!define_label(item, pc)) return false;
      ++i;
      continue;
    }

    if (item->kind != TOKEN_INSTRUCTION_KINDS) {
      assembler_report(item, "expected instruction, got '%s'", item->text);
      return false;
    }

    const char *mnemonic = item->text;
    ++i;

    if (is_no_operand_instruction(mnemonic)) {
      ++pc;
      ++pc;
      continue;
    }

    if (is_jump_instruction(mnemonic)) {
      if (i >= items->count ||
          (items->items[i].kind != TOKEN_SYMBOL_KINDS &&
           items->items[i].kind != TOKEN_NUMBER_KINDS)) {
        assembler_report(item, "%s requires a label or numeric target", mnemonic);
        return false;
      }
      ++i;
      pc += 2;
      continue;
    }

    if (is_register_unary_instruction(mnemonic)) {
      if (i >= items->count || items->items[i].kind != TOKEN_REGISTER_KINDS) {
        assembler_report(item, "%s requires a register", mnemonic);
        return false;
      }
      ++i;
      pc += 2;
      continue;
    }

    if (is_binary_instruction(mnemonic)) {
      if (i >= items->count || items->items[i].kind != TOKEN_REGISTER_KINDS) {
        assembler_report(item, "%s requires a destination register", mnemonic);
        return false;
      }
      ++i;

      if (i >= items->count || items->items[i].kind != TOKEN_COMMA_KINDS) {
        assembler_report(item, "expected ',' after destination register");
        return false;
      }
      ++i;

      if (is_memory_instruction(mnemonic)) {
        if (i >= items->count || items->items[i].kind != TOKEN_LBRCK_KINDS) {
          assembler_report(item, "%s requires '[' before operand", mnemonic);
          return false;
        }
        ++i;
      }

      if (i >= items->count ||
          (items->items[i].kind != TOKEN_REGISTER_KINDS &&
           items->items[i].kind != TOKEN_NUMBER_KINDS)) {
        assembler_report(item, "invalid operand for %s", mnemonic);
        return false;
      }
      ++i;

      if (is_memory_instruction(mnemonic)) {
        if (i >= items->count || items->items[i].kind != TOKEN_RBRCK_KINDS) {
          assembler_report(item, "%s requires ']' after operand", mnemonic);
          return false;
        }
        ++i;
      }

      pc += 2;
      continue;
    }

    assembler_report(item, "unsupported instruction '%s'", mnemonic);
    return false;
  }

  return true;
}

static bool resolve_target(const AssemblerItem *item, u8 *target)
{
  u16 value = 0;

  if (item->kind == TOKEN_NUMBER_KINDS) {
    if (!parse_number(item->text, &value)) {
      assembler_report(item, "invalid numeric target '%s'", item->text);
      return false;
    }
    if (value > 0x7F) {
      assembler_report(item, "jump target %u does not fit in 7 bits", value);
      return false;
    }
    *target = (u8)value;
    return true;
  }

  if (item->kind != TOKEN_SYMBOL_KINDS) {
    assembler_report(item, "expected label or numeric target");
    return false;
  }

  AssemblerSymbolTable *symbol = assembler_symbol_table_lookup(item->text);
  if (!symbol) {
    assembler_report(item, "undefined label '%s'", item->text);
    return false;
  }

  if (symbol->address < PROGRAM_START_POINT ||
      ((symbol->address - PROGRAM_START_POINT) & 1U) != 0) {
    assembler_report(item, "invalid address for label '%s'", item->text);
    return false;
  }

  u32 index = (symbol->address - PROGRAM_START_POINT) / 2U;
  if (index > 0x7F) {
    assembler_report(item, "label '%s' is out of 7-bit jump range", item->text);
    return false;
  }

  *target = (u8)index;
  return true;
}

static bool emit_instruction(const AssemblerItemList *items, size_t *index,
                             AssemblerStringBuffer *bin)
{
  const AssemblerItem *item = &items->items[*index];
  const char *mnemonic = item->text;
  u8 op = OpCodeSearchIns(instruction, mnemonic);
  u16 encoded = (u16)op << 11;
  ++*index;

  if (is_no_operand_instruction(mnemonic)) {
    assembler_buffer_append(bin, (char[5]){0}, 0);
    char hex[5];
    snprintf(hex, sizeof(hex), "%04X", encoded);
    assembler_buffer_append(bin, hex, 4);
    return true;
  }

  if (is_jump_instruction(mnemonic)) {
    if (*index >= items->count) {
      assembler_report(item, "%s requires a target", mnemonic);
      return false;
    }
    u8 target;
    if (!resolve_target(&items->items[*index], &target)) return false;
    encoded |= target;
    ++*index;
  } else if (is_register_unary_instruction(mnemonic)) {
    if (*index >= items->count || items->items[*index].kind != TOKEN_REGISTER_KINDS) {
      assembler_report(item, "%s requires a register", mnemonic);
      return false;
    }
    int reg = register_index(items->items[*index].text);
    if (reg < 0) {
      assembler_report(&items->items[*index], "invalid register '%s'", items->items[*index].text);
      return false;
    }
    encoded |= (u16)reg << 8;
    ++*index;
  } else if (is_binary_instruction(mnemonic)) {
    if (*index >= items->count || items->items[*index].kind != TOKEN_REGISTER_KINDS) {
      assembler_report(item, "%s requires a destination register", mnemonic);
      return false;
    }
    int dreg = register_index(items->items[*index].text);
    if (dreg < 0) {
      assembler_report(&items->items[*index], "invalid register '%s'", items->items[*index].text);
      return false;
    }
    encoded |= (u16)dreg << 8;
    ++*index;

    if (*index >= items->count || items->items[*index].kind != TOKEN_COMMA_KINDS) {
      assembler_report(item, "expected ',' after destination register");
      return false;
    }
    ++*index;

    bool memory = is_memory_instruction(mnemonic);
    if (memory) {
      if (*index >= items->count || items->items[*index].kind != TOKEN_LBRCK_KINDS) {
        assembler_report(item, "%s requires '[' before operand", mnemonic);
        return false;
      }
      ++*index;
    }

    if (*index >= items->count) {
      assembler_report(item, "missing operand for %s", mnemonic);
      return false;
    }

    const AssemblerItem *operand = &items->items[*index];
    if (operand->kind == TOKEN_REGISTER_KINDS) {
      int reg = register_index(operand->text);
      if (reg < 0) {
        assembler_report(operand, "invalid register '%s'", operand->text);
        return false;
      }
      encoded |= (u16)1 << 7;
      encoded |= (u16)reg;
    } else if (operand->kind == TOKEN_NUMBER_KINDS) {
      u16 value;
      if (!parse_number(operand->text, &value)) {
        assembler_report(operand, "invalid numeric operand '%s'", operand->text);
        return false;
      }
      if (value > 0x7F) {
        assembler_report(operand, "operand %u does not fit in 7 bits", value);
        return false;
      }
      encoded |= value;
    } else {
      assembler_report(operand, "invalid operand '%s'", operand->text);
      return false;
    }
    ++*index;

    if (memory) {
      if (*index >= items->count || items->items[*index].kind != TOKEN_RBRCK_KINDS) {
        assembler_report(item, "%s requires ']' after operand", mnemonic);
        return false;
      }
      ++*index;
    }
  } else {
    assembler_report(item, "unsupported instruction '%s'", mnemonic);
    return false;
  }

  char hex[5];
  snprintf(hex, sizeof(hex), "%04X", encoded);
  assembler_buffer_append(bin, hex, 4);
  return true;
}

int main(int argc, char **argv)
{
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <file>\n", argv[0]);
    return EXIT_FAILURE;
  }

  assembler_free_symbol_table();

  AssemblerLexer lexer = assembler_lexer_new(
      argv[1],
      mnemonics_list, ARRAY_SIZE(mnemonics_list),
      registers_list, ARRAY_SIZE(registers_list),
      NULL, 0);

  assembler_lexer_tokenize(&lexer);

  AssemblerItemList items = {0};
  AssemblerToken *token;
  while ((token = assembler_lexer_next_token(&lexer)) != NULL) {
    if (!item_list_push(&items, token)) {
      fprintf(stderr, "%s: error: out of memory while collecting tokens\n", argv[1]);
      free(token);
      item_list_free(&items);
      assembler_lexer_free(&lexer);
      assembler_free_symbol_table();
      return EXIT_FAILURE;
    }
    free(token);
  }

  for (size_t left = 0, right = items.count ? items.count - 1 : 0;
       left < right; ++left, --right) {
    AssemblerItem tmp = items.items[left];
    items.items[left] = items.items[right];
    items.items[right] = tmp;
  }

  if (!first_pass(&items)) {
    item_list_free(&items);
    assembler_lexer_free(&lexer);
    assembler_free_symbol_table();
    return EXIT_FAILURE;
  }

  AssemblerStringBuffer binary = {0};
  size_t index = 0;
  while (index < items.count) {
    if (items.items[index].kind == TOKEN_LABLE_KINDS) {
      ++index;
      continue;
    }
    if (items.items[index].kind != TOKEN_INSTRUCTION_KINDS ||
        !emit_instruction(&items, &index, &binary)) {
      free(binary.data);
      item_list_free(&items);
      assembler_lexer_free(&lexer);
      assembler_free_symbol_table();
      return EXIT_FAILURE;
    }
  }

  fwrite(binary.data, 1, binary.count, stdout);
  fputc('\n', stdout);

  free(binary.data);
  item_list_free(&items);
  assembler_lexer_free(&lexer);
  assembler_free_symbol_table();
  return EXIT_SUCCESS;
}
