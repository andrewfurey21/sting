/*

rv32i assembler.

*/

#include "../include/sting.h"

b8 is_alpha(i8 byte) {
  return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

b8 is_octal_char(i8 byte) {
  return (byte >= '0' && byte <= '7');
}

b8 is_location_counter(i8 byte) {
  return byte == '.';
}

b8 is_start_of_identifier(i8 byte) {
  return is_alpha(byte) || is_location_counter(byte) || byte == '$' || byte == '_';
}

b8 is_identifier(i8 byte) {
  return is_start_of_identifier(byte) || is_number(byte);
}

b8 is_integer_related(i8 byte) {
  return is_hexadecimal(byte) || byte == 'x' || byte == 'b';
}

// TODO: double check before using that these are everything.
b8 is_named_escape_char(i8 byte) {
  return byte == '\'' || byte == '"' || byte == '?' || byte == '\\' ||
         byte == 'a'  || byte == 'b' || byte == 'f' || byte == 'n'  ||
         byte == 'r'  || byte == 't' || byte == 'v' || byte == '0';
}

i8 named_escape_char_to_real_char(i8 byte) {
  switch (byte) {
    case '0' : return '\0';
    case '\'': return '\'';
    case '"' : return '"';
    case '?' : return '\?';
    case '\\': return '\\';
    case 'a' : return '\a';
    case 'b' : return '\b';
    case 'f' : return '\f';
    case 'n' : return '\n';
    case 'r' : return '\r';
    case 't' : return '\t';
    case 'v' : return '\v';
  }

  return -1;
}

enum Token_Type : u32 {

  TT_ERROR = 128,
  TT_UNKNOWN,

  TT_IDENTIFIER,

  TT_INTEGER_LITERAL, // Could be local label.
  TT_STRING_LITERAL,
  TT_CHAR_LITERAL,

  TT_LOCATION_COUNTER,

  TT_LEFT_SHIFT,
  TT_RIGHT_SHIFT,

  TT_COMMA = ',',
  TT_COLON = ':',
  TT_SEMICOLON = ';',
  TT_LEFT_PAREN = '(',
  TT_RIGHT_PAREN = ')',
  TT_NEWLINE = '\n',

  TT_PLUS = '+',
  TT_MINUS = '-',
  TT_STAR = '*',
  TT_SLASH = '/',
  TT_AND = '&',
  TT_OR = '|',
  TT_XOR = '^',
  TT_NOT = '~',
  TT_MOD = '%',
  TT_AT = '@',

};

typedef enum Token_Type Token_Type;

struct Token {

  Token_Type type;

  file_location location;

  u32 byte_index;
  u32 bytes_used;

  error e;

};

typedef struct Token Token;

Token token_setup(Token_Type type, u32 byte_index, u32 bytes_used) {
  Token t = {
    .type = type,
    .byte_index = byte_index,
    .bytes_used = bytes_used,
  };

  error_set(&t.e, NO_ERROR_YET, NULL);

  return t;
}

void token_error(Token *token, const char *msg) {
  token->type = TT_ERROR;
  error_set(&token->e, FAILED, msg);
}

struct Tokens {

  file  *f;
  Token *tokens;
  u32   reserved;
  u32   used;
  file_location current_location;

};

typedef struct Tokens Tokens;

Tokens tokens_setup(file *f, Token *memory, u32 bytes_reserved) {
  PANIC_IF((usize)memory % alignof(Token) != 0, "Incorrect alignment for token memory.");
  return (Tokens) {
    .f = f,
    .tokens = memory,
    .reserved = bytes_reserved / sizeof(Token),
    .used = 0,
    .current_location.line = 1,
    .current_location.column = 1,
  };
}

Token tokens_get(Tokens *tokens, u32 token_index) {
  PANIC_IF(token_index >= tokens->used,
          "Accessing token at index %d when length is %d.",
           token_index, tokens->used);

  return tokens->tokens[token_index];
}

// returns number of bytes Token t consumed.
u32 tokens_append(Tokens *tokens, Token t) {
  PANIC_IF(tokens->used >= tokens->reserved,
           "Not enough tokens allocated (%d)", tokens->reserved);

  PANIC_IF(t.type == TT_UNKNOWN,
           "Unknown token at %d:%d should have been handled by assembler.",
           tokens->current_location.line, tokens->current_location.column);

  PANIC_IF(t.type == TT_ERROR,
           "Lexing error at %d:%d : %s.",
           tokens->current_location.line, tokens->current_location.column, t.e.message);

  tokens->tokens[tokens->used] = t;
  tokens->tokens[tokens->used].location = tokens->current_location;
  tokens->used++;

  file_location_move_until(&tokens->current_location, tokens->f, t.byte_index, t.bytes_used);
  return t.bytes_used;
}

u32 num_bytes_until_non_escaped_char_including_match(file *f, u32 byte_index, i8 match) {
  u32 length = 0;
  b8 escaped = false;

  while (byte_index + length < f->bytes_used) {
    i8 current_byte = file_read_byte(f, byte_index + length);
    if (!escaped && current_byte == '\\') {
      escaped = true;
    } else {
      if (!escaped && current_byte == '"' && length > 0) {
        length++;
        break;
      }
      escaped = false;
    }

    length++;
  }

  return length;
}

Token tokenize_string_or_char(file *f, u32 byte_index) {
  // char: 'a' '\'' '\x7f' '\177' '\0'
  i8 first_byte = file_read_byte(f, byte_index);
  PANIC_IF(first_byte != '\'' && first_byte != '"',
           "Start of string or char should be \" or ', not '%c'.",
           first_byte);

  u32 length = num_bytes_until_non_escaped_char_including_match(f, byte_index, first_byte);

  Token_Type type = first_byte == '\'' ? TT_CHAR_LITERAL : TT_STRING_LITERAL;
  Token token = token_setup(type, byte_index, length);

  if (byte_index + length >= f->bytes_used) {
    const char * msg = type == TT_CHAR_LITERAL ?
                       "Couldn't find end of char" :
                       "Couldn't find end of string";

    token_error(&token, msg);
  }

  return token;
}

Token tokenize_integer(file *f, u32 byte_index) {
  // integer: [1-9] || 0b10 || 0x0-F || 00-7
  i8 current_byte = file_read_byte(f, byte_index);
  PANIC_IF(!is_number(current_byte),
           "Number should start with number, not '%c'.", current_byte);

  u32 length = 1;
  b8 bad_number = false;
  while (byte_index + length < f->bytes_used) {
    current_byte = file_read_byte(f, byte_index + length);
    if (!is_identifier(current_byte)) {
      break;
    } else if (!is_integer_related(current_byte)) {
      bad_number = true;
    }

    length++;
  }

  if (bad_number) {
    Token error = token_setup(TT_ERROR, byte_index, length);
    token_error(&error, "Bad number.");
  }

  // Not guaranteed to be correct still, gets checked during parsing.
  return token_setup(TT_INTEGER_LITERAL, byte_index, length);
}

Token tokenize_identifier(file *f, u32 byte_index) {
  // location counter: .
  // identifier: $_.a-zA-Z1-9 doesn't start with number.
  i8 first_byte = file_read_byte(f, byte_index);
  PANIC_IF(!is_start_of_identifier(first_byte), "Bad start to identifier: '%c'.", first_byte);

  u32 length = 1;
  while (byte_index + length < f->bytes_used) {
    i8 current_byte = file_read_byte(f, byte_index + length);
    if (!is_identifier(current_byte)) {
      break;
    }

    length++;
  }

  if (length == 1 && is_location_counter(first_byte)) {
    return token_setup(TT_LOCATION_COUNTER, byte_index, 1);
  }

  return token_setup(TT_IDENTIFIER, byte_index, length);
}

Token tokenize_shift(file *f, u32 byte_index) {
  i8 current_byte = file_read_byte(f, byte_index);
  PANIC_IF(current_byte != '>' || current_byte != '<',
           "Expected > or < when lexing a shift operator, not '%c'.",
           current_byte);

  Token shift = token_setup(TT_UNKNOWN, byte_index, 1);

  if (byte_index + 1 >= f->bytes_used) {
    token_error(&shift, "Unknown token.");
    return shift;
  }

  i8 next_byte = file_read_byte(f, byte_index + 1);

  if (current_byte == next_byte) {
    shift.type = current_byte == '<' ? TT_LEFT_SHIFT : TT_RIGHT_SHIFT;
  } else {
    token_error(&shift, "Unknown token after trying shift.");
  }

  shift.bytes_used = 2;
  return shift;
}

void tokenize(Tokens *tokens) {
  tokens->used = 0;
  file_location_reset(&tokens->current_location);

  u32 token_length = 0;
  u32 byte_index = 0;

  for (; byte_index < tokens->f->bytes_used; byte_index += token_length) {
    i8 current_byte = file_read_byte(tokens->f, byte_index);

    if (is_non_newline_whitespace(current_byte)) {
      token_length = skip_non_newline_whitespace(tokens->f, &tokens->current_location, byte_index);
      continue;
    }

    switch (current_byte) {
      // If there's an error, token_length = 0 & token_type = TT_ERROR
      case ',': case ':':
      case ';': case '(':
      case ')': case '\n':
      case '+': case '-':
      case '*': case '/':
      case '&': case '|':
      case '^': case '~':
      case '@': case '%': {
        Token_Type type = current_byte;
        Token token = token_setup(type, byte_index, 1);
        token_length = tokens_append(tokens, token);
      } break;
      case '>':
      case '<':
        token_length = tokens_append(tokens, tokenize_shift(tokens->f, byte_index));
        break;
      case '#':
        token_length = num_bytes_until_matching_byte_or_eof(tokens->f, byte_index, '\n');
        file_location_move_until(&tokens->current_location, tokens->f, byte_index, token_length);
        break;
      case '"':
      case '\'':
        token_length = tokens_append(tokens, tokenize_string_or_char(tokens->f, byte_index));
        break;
      default: {
        Token token = token_setup(TT_UNKNOWN, byte_index, 1);

        if (is_number(current_byte)) {
          token = tokenize_integer(tokens->f, byte_index);
        } else if (is_start_of_identifier(current_byte)) {
          token = tokenize_identifier(tokens->f, byte_index);
        } else {
          token_error(&token, "Unknown token");
        }

        token_length = tokens_append(tokens, token);
      }
    }

    PANIC_IF(token_length == 0, "Unknown character '%c' at line %d:%d. Token error: %s",
             current_byte,
             tokens->current_location.line,
             tokens->current_location.column,
             tokens->tokens[tokens->used - 1].e.message);

  }

  PANIC_IF(byte_index != tokens->f->bytes_used,
           "File size is %d, but ended at %d.",
           tokens->f->bytes_used, byte_index);
}

void tokens_display(Tokens *tokens) {
  for (u32 i = 0; i < tokens->used; i++) {
    Token t = tokens_get(tokens, i);
    switch (t.type) {
      case TT_ERROR: case TT_UNKNOWN: PANIC("Cannot display error or unknown token type.");

      case TT_IDENTIFIER:
        printf(RED("Identifier")": %*.s", t.bytes_used, tokens->f->data + t.byte_index);
        break;

      case TT_INTEGER_LITERAL:
        printf(GREEN("Integer")": %*.s", t.bytes_used, tokens->f->data + t.byte_index);
        break;

      case TT_CHAR_LITERAL:
        printf(BLUE("Character")": %*.s", t.bytes_used, tokens->f->data + t.byte_index);
        break;

      case TT_STRING_LITERAL:
        printf("String: %*.s", t.bytes_used, tokens->f->data + t.byte_index);
        break;

      default: printf(YELLOW("%.*s"), t.bytes_used, tokens->f->data + t.byte_index);
    }
    printf("\n");
  }
}

i32 main(i32 argc, char **argv) {

  i32 num_files = argc - 1;
  PANIC_IF(num_files < 2 || num_files % 2 != 0,
           "Expected assembly file names followed by binary name.");

  // TODO: calibrate these at runtime
  const u32 file_size   =  2 KB;
  const u32 binary_size =  2 KB;
  const u32 tokens_size =  8 KB;
  const u32 memory_size = 32 KB;
  u8 memory[memory_size];

  Arena arena    = arena_setup(memory, memory_size);
  file  assembly = file_setup(arena_alloc(&arena, file_size, 1),
                              file_size,
                              NULL);
  Tokens tokens  = tokens_setup(&assembly,
                                arena_alloc(&arena, tokens_size, alignof(Token)),
                                tokens_size);

  for (u32 i = 0; i < num_files; i += 2) {
    file_change_path(&assembly, argv[i + 1]);

    file_read_into_memory(&assembly);

    if (file_failed(&assembly)) {
      NOTE("Could not read %s.", assembly.path);
      file_close(&assembly);
      continue;
    }

    tokenize(&tokens);
    tokens_display(&tokens);

  }
}
