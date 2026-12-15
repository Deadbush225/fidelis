# Fidelis Lexer Design

## Purpose and scope

The lexer converts a Fidelis source stream into a sequence of tokens. It reads
one character at a time and classifies lexemes; it does not check whether the
resulting token sequence forms a valid program. Grammar checks, such as whether
an identifier is valid in a particular declaration, belong to a later parser
stage.

The implementation is in [`src/lexer.c`](../src/lexer.c). Public token types
and function declarations are in [`include/lexer.h`](../include/lexer.h). The
demo program in `src/main.c` repeatedly requests tokens and prints them.

## Token interface

`getNextToken(FILE *source, FILE *transition)` returns one `Token` at a time.
A token contains:

- `type`: a `TokenType` enum value.
- `lexeme`: a null-terminated character array with capacity for 255
  characters plus the terminator.
- `transitions`: a null-terminated string containing the DFA state path for
  this token, with capacity for 511 characters plus the terminator.
- `line` and `column`: the 1-based starting position of the token.

The token types are grouped in `lexer.h` as literals, keywords, operators,
delimiters, brackets, comments, `TOKEN_EOF`, and ten specific error types.
`getTokenTypeName()` maps a token type to its printable name.
For compatibility, `lexer.h` also defines aliases for common operator names,
such as `TOKEN_PLUS` for `TOKEN_ADDITION` and `TOKEN_EQ` for `TOKEN_EQUALITY`.

The caller supplies the input stream and a writable transition-log stream.
When `lexerLoggingEnabled` is true, `getNextToken()` writes detailed scanning
messages to standard output and to the transition-log stream. Logging is
disabled by default. The caller owns both streams and is responsible for
closing them. Continue calling `getNextToken()` until it returns `TOKEN_EOF`.

## Scanning model

Each call to `getNextToken()` starts in `STATE_START`, consumes characters
with `fgetc()`, and advances through `LexerState` values until it reaches
`STATE_DONE`. The DFA state and lexeme are local to that call. The `FILE *`
position and file-scope line/column counters preserve progress between calls.

At the start state, the lexer:

1. Skips whitespace.
2. Selects a scanning path for comments, numbers, strings, characters,
   operators, delimiters, brackets, or words.
3. Returns a token when the current lexeme is complete.

For tokens that need to inspect one character beyond their end, the lexer uses
`ungetc()` to return that character to the stream. The next call can then
process it as the start of the next token.

For each token, the lexer records the DFA states it visits in
`Token.transitions`, starting at `STATE_START` and appending a state when the
scanner changes state. Leading whitespace is skipped without being included in
the path. The lexer also writes per-character consumption and token
acceptance/error messages to standard output and the supplied transition log.

### Overall flow

The lexer scans the source stream one token at a time. Each call to
`getNextToken()` skips leading whitespace, follows the appropriate DFA path,
then returns one token with its source position and state trace.

```text
source.fdls
    |
    v
getNextToken()
    |
    +--> skip leading whitespace
    |
    +--> STATE_START: inspect first character
    |       |
    |       +--> digit ------> number states
    |       +--> letter/_ ---> keyword or identifier states
    |       +--> quote ------> string or character states
    |       +--> slash ------> comment or division states
    |       +--> operator ---> operator/lookahead states
    |       `--> punctuation or unknown character
    |
    +--> consume characters belonging to this lexeme
    +--> push back lookahead that belongs to the next token
    +--> return Token { type, lexeme, line, column, transitions }
    |
    `--> caller requests the next token until TOKEN_EOF
```

### Worked scan: a declaration

For the source:

```fidelis
int x = 12;
```

`getNextToken()` is called repeatedly. Whitespace separates tokens but is not
returned as a token. The result is approximately:

```text
Position  Token type    Lexeme  DFA transitions
1:1       INT           int     STATE_START -> STATE_I -> STATE_IN_KW -> STATE_INT
1:5       IDENTIFIER    x       STATE_START -> STATE_IN_IDENTIFIER
1:7       ASSIGNMENT    =       STATE_START -> STATE_IN_EQUALS
1:9       INT_LITERAL   12      STATE_START -> STATE_IN_NUMBER
1:11      SEMICOLON     ;       STATE_START
1:12      EOF           ""      STATE_START
```

For `int`, the first character selects the `i` keyword branch; the following
characters reach the `int` candidate state. The lexer checks the next character
to confirm the keyword boundary, then pushes that whitespace back so the next
call can skip it. The identifier and integer paths similarly read one
character beyond their lexeme, then return that character to the stream.

`=` uses a lookahead state to decide whether it is assignment or part of `==`.
Since the following character is whitespace, it returns `ASSIGNMENT` and
pushes the whitespace back. `;` is emitted directly from the start state
without an additional DFA state. At end-of-file, a separate call returns
`TOKEN_EOF`.

The token stream describes lexical units only. Whether these tokens form a
valid declaration is decided by the parser, not by the lexer.

### Identifiers and keywords

Words beginning with a letter or underscore are scanned as identifiers or as
keywords. The keyword implementation is a trie-like DFA: the first character
selects a branch, and subsequent states match the rest of a keyword. If the
characters stop matching a keyword but remain part of a word, scanning falls
back to `STATE_IN_IDENTIFIER`.

Keyword states only emit a keyword when the next character is not a letter,
digit, or underscore. Therefore a longer word beginning with a keyword spelling
is treated as an identifier (for example, `integer` is not the `int` keyword
followed by `eger`).

The ordinary identifier continuation rule is letters, digits, and underscores.
The lexer recognizes tokens; it does not reject a whole string such as
`user-name` as an invalid identifier. It instead emits an identifier, a minus
operator, and another identifier, and `total sum` becomes two identifier
tokens. A word that starts with a digit, such as `1stPlace`, is consumed as a
whole and reported as `TOKEN_ERR_INVALID_NUMBER` instead of being split into a
number and an identifier. Identifiers longer than the 32-character limit are
reported as `TOKEN_ERR_IDENTIFIER_TOO_LONG`.

The keyword DFA uses helper macros in `lexer.c`:

- `CASE_X_BRANCH_TO` follows a matching character to the next keyword state.
- `ELSE_CHECK_IF_POSSIBLE_IDENTIFIER` falls back to identifier handling when
  the current characters do not match a keyword branch.
- `CAN_WE_BRANCH_OR_IDENTIFIER` advances a keyword match or continues scanning
  the input as an identifier.
- `CONFIRM_KEYWORD_OR_IDENTIFIER` emits a completed keyword at a word boundary,
  or continues as an identifier if more identifier characters follow.
- `CONSUME_CHAR` appends one character while keeping the lexeme inside its
  buffer.

The noise words `is`, `do`, and `to` are returned as
`TOKEN_NOISE_WORD`. The lexer does not discard them; a caller that wants to
ignore noise words must filter that token type.

The keyword paths are case-sensitive. Most are lowercase; the input spellings
for the I/O keywords are `readLine` and `readInt`. `string` shares its `s`
entry with `state` and branches on the second character, so the two keywords do
not shadow one another.

### Numbers

An initial digit enters the integer state. Further digits extend the integer;
a period switches scanning to the float state. Digits after the period extend
the float. If a letter or underscore immediately follows the digits, the lexer
consumes the rest of that identifier-like sequence and emits one
`TOKEN_ERR_INVALID_NUMBER` (for example, `42items` is not split into an
integer and an identifier). Otherwise, the first character that does not
belong to the number is put back for the next token.

The current implementation requires at least one digit after the decimal
point, so `42.` produces `TOKEN_ERR_MALFORMED_FLOAT`. It does not recognize a
leading decimal point as a float, exponent notation, or validate numeric range.

### Strings and characters

Double-quoted input is scanned as a string until the next unescaped double
quote. A backslash keeps the following byte inside the string, so `"a\"b"` is a
single `TOKEN_STRING_LITERAL`. Escapes are preserved verbatim in the lexeme;
the lexer does not decode them. A backslash also causes a following newline or
carriage return to be consumed as string content. An unescaped newline,
carriage return, or end-of-file before the closing quote produces
`TOKEN_ERR_UNTERMINATED_STRING`. If EOF immediately follows a backslash, the
lexer attempts to append the EOF value to the lexeme before reporting the
unterminated string.

Single-quoted input is scanned as a character literal. On reaching a closing
quote, the current implementation accepts one content byte, such as `'A'`, or
two content bytes when the first is a backslash, such as `'\n'` or `'\\'`.
These escape-shaped forms are accepted lexically; the lexer does not decode or
validate the escape. A quote immediately after a backslash is still handled as
the closing quote, not as escaped content.

An empty literal produces `TOKEN_ERR_EMPTY_CHAR`. A closing quote after other
overlong content produces `TOKEN_ERR_CHAR_TOO_LONG`. A third content byte
switches the scanner into too-long recovery, which consumes through the next
single quote, newline, carriage return, or EOF. If EOF, newline, or carriage
return is reached while still in the ordinary character state, the result is
`TOKEN_ERR_UNTERMINATED_CHAR` regardless of how many bytes were accumulated;
for example, two ordinary content bytes followed by EOF are unterminated.

### Error tokens

The lexer returns a specific error token for each of ten error categories.
Their enum names and the corresponding names displayed in the symbol table
are:

| Token type | Display name | When it is emitted |
| --- | --- | --- |
| `TOKEN_ERR_UNTERMINATED_BLOCK_COMMENT` | `ERR_UNTERMINATED_BLOCK_COMMENT` | A block comment reaches EOF before `*/`. |
| `TOKEN_ERR_INVALID_NUMBER` | `ERR_INVALID_NUMBER` | A number is joined to identifier characters, or a float contains letters, underscores, or additional dots. |
| `TOKEN_ERR_MALFORMED_FLOAT` | `ERR_MALFORMED_FLOAT` | A decimal point after digits is not followed by a digit, as in `42.`. |
| `TOKEN_ERR_UNTERMINATED_STRING` | `ERR_UNTERMINATED_STRING` | A string reaches EOF or an unescaped newline or carriage return before its closing quote. |
| `TOKEN_ERR_UNTERMINATED_CHAR` | `ERR_UNTERMINATED_CHAR` | EOF, newline, or carriage return is reached before the closing quote while scanning an ordinary character literal. |
| `TOKEN_ERR_CHAR_TOO_LONG` | `ERR_CHAR_TOO_LONG` | A closing quote follows too much content, or a third content byte starts too-long recovery. |
| `TOKEN_ERR_EMPTY_CHAR` | `ERR_EMPTY_CHAR` | An empty character literal, `''`, is encountered. |
| `TOKEN_ERR_INVALID_OPERATOR` | `ERR_INVALID_OPERATOR` | `&` is not followed by `&`, or `|` is not followed by `|` or `>`. |
| `TOKEN_ERR_IDENTIFIER_TOO_LONG` | `ERR_IDENTIFIER_TOO_LONG` | An identifier exceeds 32 characters. |
| `TOKEN_ERR_UNRECOGNIZED` | `ERR_UNRECOGNIZED` | A character that does not begin a recognized token is encountered. |

Error tokens retain the source text accumulated in the lexeme when the lexer
detects the error. During overlong-character recovery, consumed bytes through
the closing quote are appended to the lexeme, subject to its fixed buffer
capacity; a newline, carriage return, or EOF is pushed back rather than
appended.

### Operators and punctuation

The start state directly emits single-character punctuation and simple
operators. For operator prefixes that may form multi-character operators, the
lexer reads one character of lookahead and selects the corresponding token.
Examples include:

| Input | Token |
| --- | --- |
| `+`, `+=` | `TOKEN_ADDITION`, `TOKEN_ADD_ASSIGN` |
| `-`, `-=`, `->` | `TOKEN_SUBTRACTION`, `TOKEN_SUBTRACT_ASSIGN`, `TOKEN_ARROW` |
| `*`, `*=` | `TOKEN_MULTIPLICATION`, `TOKEN_MULTIPLY_ASSIGN` |
| `%`, `%=` | `TOKEN_MODULO`, `TOKEN_MODULO_ASSIGN` |
| `=`, `==` | `TOKEN_ASSIGNMENT`, `TOKEN_EQUALITY` |
| `!`, `!=` | `TOKEN_LOGICAL_NOT`, `TOKEN_INEQUALITY` |
| `<`, `<=`; `>`, `>=` | `TOKEN_LESS_THAN`, `TOKEN_LESS_EQUAL`, `TOKEN_GREATER_THAN`, `TOKEN_GREATER_EQUAL` |
| `&&`; `||`; `|>` | `TOKEN_LOGICAL_AND`; `TOKEN_LOGICAL_OR`; `TOKEN_PIPELINE` |
| `^` | `TOKEN_EXPONENT` |
| `\` | `TOKEN_INTEGER_DIVISION` |
| `?` | `TOKEN_QUESTION` (optional-type suffix) |
| `.` | `TOKEN_DOT` (intrinsic property operator) |
| `;`, `,`, `:` | `TOKEN_SEMICOLON`, `TOKEN_COMMA`, `TOKEN_COLON` |
| `(`, `)`, `{`, `}`, `[`, `]` | Corresponding left/right parenthesis, brace, and bracket tokens |

The lexer also recognizes `/=` as `TOKEN_DIVIDE_ASSIGN` and accepts `\` and `^`
as standalone operators. A single `&` or a `|` not followed by `|` or `>`
produces `TOKEN_ERR_INVALID_OPERATOR`. Characters that are not part of a
recognized token, such as `@`, produce `TOKEN_ERR_UNRECOGNIZED`.

### Comments

`//` starts a line comment and `/*` starts a block comment. Block comments end
at the first `*/`; reaching end-of-file before that returns
`TOKEN_ERR_UNTERMINATED_BLOCK_COMMENT`.
Line comments stop at line feed or end-of-file; a carriage return is included
in the comment lexeme and does not end the comment.

Comments are currently returned as `TOKEN_LINE_COMMENT` and
`TOKEN_BLOCK_COMMENT`. They are not discarded by `getNextToken()`; the caller
decides whether to print, preserve, or ignore them.

## Current limitations and maintenance notes

- `Token.lexeme` has a fixed capacity of 256 bytes. The scanner's
  `CONSUME_CHAR()` helper stops at the capacity limit, so over-long input is
  truncated instead of writing past the buffer. Truncation is silent for
  literals and comments; identifiers longer than 32 characters instead
  produce `TOKEN_ERR_IDENTIFIER_TOO_LONG` (their lexeme is still limited to
  255 bytes).
- `Token.transitions` has a fixed capacity of 512 bytes. If a state path is too
  long to fit, additional state names are silently omitted.
- Error lexemes contain the source text accumulated when the error is detected;
  they are not structured diagnostics. Tokens include starting line and column
  fields, but errors do not gain additional structured diagnostic details.
  Recovery from a malformed construct is limited.
- Numeric literals have limited lexical validation: exponents and numeric
  range are not checked, and a float requires at least one digit after its
  decimal point.
- Call `resetLexerPosition()` before starting a new source stream if the same
  process lexes multiple files; line and column are file-scope state.
- The code is the source of truth for actual behavior. When language rules
  change, update the DFA, token definitions, examples, and tests together.

## Trying the lexer

Build with the Windows helper script, then pass a `.fdls` source file:

```powershell
.\compile.cmd
.\fidelis.exe samples\error\part-of-lexical-checking\test_features.fdls
```

The demo requires an input-file argument. It writes the token table, including
each token's state path, to `outputs/symbol_table.txt`. The current CLI does
not create `outputs/transition_trace.txt` and passes a null transition-log
stream to the lexer. Detailed scanner messages are disabled by default; when
`lexerLoggingEnabled` is enabled, they are written to standard output and to a
transition-log stream only if the caller supplies one. The sample files
demonstrate tokenization and selected lexical errors. For example, unsupported
characters produce `TOKEN_ERR_UNRECOGNIZED`; malformed identifier-like text
demonstrates token boundaries, not parser validation.
