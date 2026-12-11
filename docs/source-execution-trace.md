# Fidelis Source Execution Trace

This document traces a complete run of `samples/basic/hello-world.fdls`.

The observed source file contains:

```fdls
// The smallest Fidelis program.
print("Hello, World!");
```

The executable processes it through four phases. The trace below explains
which C files participate and what data moves between them.

## End-to-end control flow

```mermaid
flowchart TD
    A["User runs fidelis.exe hello-world.fdls"] --> B["main.c: main()"]
    B --> C["Argument and .fdls extension validation"]
    C --> D["Create outputs directory"]
    D --> E["Phase 1: runLexer()"]

    E --> F["lexer.c: getNextToken()"]
    F --> G["DFA scans source characters"]
    G --> H["helper.c: printSymbolTableRow()"]
    H --> I["outputs/symbol_table.txt"]

    I --> J["Phase 2: runParser()"]
    J --> K["parser_core.c: parseSourceFile()"]
    K --> L["syntax.c: parseProgram()"]
    L --> M["Recursive-descent grammar rules"]
    M --> N["ParseNode tree"]
    N --> O["outputs/parse_tree.txt"]

    O --> P["Phase 3: analyzeSemantics()"]
    P --> Q["semantic.c: check types and scope"]
    Q --> R["outputs/semantic_report.txt"]

    R --> S{"Lexer, parser, and semantic checks pass?"}
    S -->|No| T["Skip execution and exit with status 1"]
    S -->|Yes| U["Phase 4: executeProgram()"]
    U --> V["interpreter.c: execute print statement"]
    V --> W["Print Hello, World!"]
    W --> X["Release parse tree and exit with status 0"]
```

## Module responsibilities

```mermaid
flowchart LR
    main["main.c\nPipeline coordinator"]
    lexerH["include/lexer.h\nToken types"]
    lexerC["src/lexer.c\nDFA scanner"]
    helperH["include/helper.h\nShared declarations"]
    helperC["src/helper.c\nTable and display helpers"]
    syntaxH["include/syntax.h\nParser and ParseNode types"]
    parserC["src/parser_core.c\nToken reader and tree storage"]
    syntaxC["src/syntax.c\nGrammar rules"]
    semanticH["include/semantic.h\nSemantic types and API"]
    semanticC["src/semantic.c\nType and scope checks"]
    interpreterH["include/interpreter.h\nRuntime types"]
    interpreterC["src/interpreter.c\nRuntime execution"]

    main --> lexerC
    lexerH --> lexerC
    helperH --> helperC
    lexerC --> helperC
    lexerC -->|"Tokens in symbol_table.txt"| parserC
    syntaxH --> parserC
    helperH --> parserC
    syntaxH --> syntaxC
    parserC --> syntaxC
    syntaxC -->|"ParseNode*"| semanticC
    syntaxH --> semanticC
    semanticH --> semanticC
    semanticC -->|"Validated ParseNode*"| interpreterC
    interpreterH --> interpreterC
```

The headers are contracts. A `.c` file includes the matching header, which
declares types and functions that other files use. The compiler and linker
resolve each declaration against the function definition in a source file.

## Source-file and function guide

The following table identifies the source file and purpose of every function
that directly controls the trace. Grammar, semantic, and interpreter helpers
are grouped when they share the same role.

| Source file | Function(s) | How it works |
|---|---|---|
| [`src/main.c`](/Users/lenovo/Desktop/fidelis/src/main.c) | `main()` | Entry point. Reads arguments, validates the `.fdls` extension, selects normal or `--check` mode, creates output paths, runs the four phases, and chooses the process exit status. |
| [`src/main.c`](/Users/lenovo/Desktop/fidelis/src/main.c) | `runLexer()` | Opens the source, creates `symbol_table.txt`, resets lexer positions, repeatedly calls `getNextToken()`, escapes and prints each token, and returns a pass/fail status. |
| [`src/main.c`](/Users/lenovo/Desktop/fidelis/src/main.c) | `runParser()` | Calls `parseSourceFile()` with the symbol-table and parse-tree paths, then prints and returns the parser result. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`include/lexer.h`](/Users/lenovo/Desktop/fidelis/include/lexer.h) | `TokenType`, `Token` | Data contracts: `TokenType` lists all token kinds and `Token` stores a kind, lexeme, DFA transitions, line, and column. |
| [`src/lexer.c`](/Users/lenovo/Desktop/fidelis/src/lexer.c) | `resetLexerPosition()` | Resets current and previous line/column counters before a new source scan. |
| [`src/lexer.c`](/Users/lenovo/Desktop/fidelis/src/lexer.c) | `readChar()`, `unreadChar()` | `readChar()` advances the source and updates coordinates; `unreadChar()` restores the character and coordinates when DFA lookahead is needed. |
| [`src/lexer.c`](/Users/lenovo/Desktop/fidelis/src/lexer.c) | `getNextToken()` | Runs the DFA from `STATE_START`, consumes characters, recognizes comments/literals/numbers/operators/keywords, and returns one `Token`. |
| [`src/lexer.c`](/Users/lenovo/Desktop/fidelis/src/lexer.c) | `getTokenTypeName()` | Converts a `TokenType` enum value into the text written into the symbol table. |
| [`src/lexer.c`](/Users/lenovo/Desktop/fidelis/src/lexer.c) | `appendTransition()` | Adds each DFA state transition to the token's diagnostic transition text. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`include/helper.h`](/Users/lenovo/Desktop/fidelis/include/helper.h) | helper declarations | Public contract for lexeme escaping, symbol-table rows, temporary paths, phase headings, and phase badges. |
| [`src/helper.c`](/Users/lenovo/Desktop/fidelis/src/helper.c) | `escapedLexeme()` | Copies a lexeme while converting characters such as newline and tab into report-safe text. |
| [`src/helper.c`](/Users/lenovo/Desktop/fidelis/src/helper.c) | `escapeCharacter()` | Converts one special character into its display form or allocates a normal character string. |
| [`src/helper.c`](/Users/lenovo/Desktop/fidelis/src/helper.c) | `printSymbolTableRow()` | Writes one lexer token into the symbol-table table with line, column, token type, and lexeme columns. |
| [`src/helper.c`](/Users/lenovo/Desktop/fidelis/src/helper.c) | `makeTempPath()` | Creates a process-specific temporary report path for `--check` mode. |
| [`src/helper.c`](/Users/lenovo/Desktop/fidelis/src/helper.c) | `printPhaseHeader()`, `phaseBadge()` | Print consistently formatted phase headings and PASS/SKIP/FAIL labels. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`include/syntax.h`](/Users/lenovo/Desktop/fidelis/include/syntax.h) | `SymbolEntry`, `ParseNode`, `Parser` | Shared parser contracts. `SymbolEntry` represents one symbol-table token, `ParseNode` represents a syntax-tree node, and `Parser` holds parser state. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `createNode()`, `addChildNode()`, `addChildNodeAt()` | Allocate and populate parse-tree nodes and append children in dynamic arrays. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `wrapChildrenFrom()` | Groups an existing child range under a new labeled parse-tree wrapper node. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `readNextEntry()` | Reads and trims one row from `symbol_table.txt`, converts it into `SymbolEntry`, skips comments/noise, and joins wrapped lexeme rows. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `initParser()` | Opens the symbol table and parse output, creates the `Program` root, resets parser state, and reads the first token. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `advanceToken()` | Consumes the current token, adds a terminal node to the parse tree, and loads the next `SymbolEntry`. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `checkToken()`, `checkTokenAny()`, `matchToken()` | Look ahead or consume one or several expected token types. `matchToken()` advances only on success. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `parseSourceFile()` | High-level parser entry: initialize, run `parseProgram()`, print the tree, return the root to `main.c`, and close parser files. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `closeParser()`, `freeParseTree()` | Close parser file handles and recursively release parse-tree memory. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `reportError*()`, `panicRecovery()` | Report syntax diagnostics with source positions and skip to synchronization tokens after an error. |
| [`src/parser_core.c`](/Users/lenovo/Desktop/fidelis/src/parser_core.c) | `printParseTree()`, `printSourceSnippet()` | Print the parse tree and the relevant source line/column in diagnostics. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseProgram()` | Top-level recursive-descent rule: repeatedly parses statements until EOF and fails if any statement encountered an error. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseStatement()`, `parseBlockStatement()`, `parseSimpleStatement()` | Select and parse a statement category, including braces, declarations, assignments, prints, and control flow. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseVarDecl()`, `parseAssignment()`, `parseType()`, `parseParamList()`, `parseArgList()` | Recognize variables/types, assignment operations, function parameters, and function arguments. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parsePrintStmt()`, `parseIfStmt()`, `parseLoopStmt()`, `parseForStmt()` | Recognize print, conditional, loop, and for-loop grammar productions. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseMatchStmt()`, `parseTransitionStmt()`, `parseReturnStmt()`, `parseSleepStmt()` | Recognize match branches, state transitions, return values, and sleep calls. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseFnDecl()`, `parseStateDecl()`, `parseReactDecl()` | Recognize function, state, and reactive watcher declarations. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parseExpression()` and precedence functions | Parse expressions in precedence order: pipeline and ternary, logical OR/AND, equality, relational, additive, multiplicative, unary, exponent, postfix, and primary. |
| [`src/syntax.c`](/Users/lenovo/Desktop/fidelis/src/syntax.c) | `parsePrimaryExpr()` | Parse the smallest expression unit: literal, identifier, array/function call, or a parenthesized expression. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`include/semantic.h`](/Users/lenovo/Desktop/fidelis/include/semantic.h) | `SemType`, `Symbol`, `Scope`, `SemanticAnalyzer` | Semantic data contracts for types, declared names, lexical scopes, diagnostics, and analyzer state. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `analyzeSemantics()` | Creates a report and scopes, registers top-level declarations, traverses statements and expressions, writes the symbol table/report, and returns success when there are no errors. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `pushScope()`, `popScope()`, `lookupSymbol()`, `defineSymbol()` | Create and close scopes, find variables/functions, and detect duplicate or unknown declarations. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `resolveTypeNode()`, `formatSemType()` | Convert parse-tree type syntax into `SemType` and format a type for reports. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `analyzeExpression()`, `analyzeBinaryChain()`, `validateCall()` | Infer expression types, validate binary operations, and check function name/argument counts/types. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `analyzeVarDecl()`, `analyzeAssignment()`, `analyzeReturnStmt()`, and statement analyzers | Validate declarations, assignments, returns, print/sleep, conditionals, loops, matches, transitions, states, reactions, and functions. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `semError()`, `semWarning()`, `printDiagBox()` | Report semantic failures and warnings at the exact parse-tree line/column. |
| [`src/semantic.c`](/Users/lenovo/Desktop/fidelis/src/semantic.c) | `hoistTopLevelDecls()`, `writeSymbolTableReport()`, `cleanupAnalyzer()` | Register declarations before validation, print scoped symbols, and release analyzer memory/file handles. |

| Source file | Function(s) | How it works |
|---|---|---|
| [`include/interpreter.h`](/Users/lenovo/Desktop/fidelis/include/interpreter.h) | `Value`, `Env`, `FnEntry`, `StateEntry`, `ReactEntry`, `Interpreter` | Runtime contracts for values, variables/scopes, function/state/react registries, control flow, and interpreter limits. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `executeProgram()` | Creates the runtime environment and registries, hoists declarations, executes top-level statements, cleans up, and reports success/failure. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `registerDeclarations()` | Pre-registers functions, states, and reactive watchers so later code can reference declarations. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `createEnv()`, `destroyEnv()`, `envDefine()`, `envLookup()` | Manage nested variable scopes and locate variable bindings. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `makeInt()`, `makeFloat()`, `makeBool()`, `makeChar()`, `makeStringCopy()`, `makeArray()`, `makeNull()` | Construct typed runtime values. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `evalExpression()`, `evalBinaryOp()`, `evalBinaryChain()` | Traverse expression nodes and compute a typed runtime `Value`. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `invokeFunctionCall()`, `builtinReadLine()`, `builtinReadInt()`, `builtinReplace()` | Execute calls and built-in operations. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `execVarDecl()`, `execAssignment()`, `execEnsureStmt()` | Create variables, update bindings, and evaluate ensure assertions. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `execPrintStmt()`, `execSleepStmt()`, `execTransitionStmt()` | Print values, pause execution, and change the active state. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `execIfStmt()`, `execLoopStmt()`, `execForStmt()`, `execMatchStmt()`, `execReturnStmt()` | Execute control-flow nodes and set interpreter flow signals. |
| [`src/interpreter.c`](/Users/lenovo/Desktop/fidelis/src/interpreter.c) | `execBlock()`, `execStatement()`, `cleanupInterpreter()` | Execute nested blocks/statements, maintain child scopes, and release runtime memory. |

## Phase 1: lexical analysis

`main.c` calls `runLexer()`.

```mermaid
sequenceDiagram
    participant Main as main.c
    participant Lexer as lexer.c
    participant Helper as helper.c
    participant Table as symbol_table.txt

    Main->>Lexer: resetLexerPosition()
    loop One token at a time
        Main->>Lexer: getNextToken(source, NULL)
        Lexer->>Lexer: Start at STATE_START
        Lexer->>Lexer: Follow DFA transitions
        Lexer-->>Main: Token + lexeme + line + column
        Main->>Lexer: getTokenTypeName(type)
        Main->>Helper: escapedLexeme(lexeme)
        Main->>Helper: printSymbolTableRow(...)
        Helper->>Table: Write token row
    end
    Main->>Table: Close symbol table after EOF
```

Generated token trace:

| Line | Column | Token type | Lexeme |
|---:|---:|---|---|
| 1 | 1 | `LINE_COMMENT` | `// The smallest Fidelis program.` |
| 2 | 1 | `PRINT` | `print` |
| 2 | 6 | `LPAREN` | `(` |
| 2 | 7 | `STRING_LITERAL` | `"Hello, World!"` |
| 2 | 22 | `RPAREN` | `)` |
| 2 | 23 | `SEMICOLON` | `;` |
| 3 | 1 | `EOF` | *empty* |

The lexer returns seven tokens. The comment is retained in the report, although
it is later ignored when the parser builds the valued parse tree.

## Phase 2: syntax analysis

`main.c` calls `runParser()`, which calls `parseSourceFile()`.

```mermaid
sequenceDiagram
    participant Main as main.c
    participant Parser as parser_core.c
    participant Grammar as syntax.c
    participant Tree as ParseNode tree
    participant Output as parse_tree.txt

    Main->>Parser: parseSourceFile(...)
    Parser->>Parser: initParser()
    Parser->>Parser: Open symbol_table.txt
    Parser->>Parser: Read first token
    Parser->>Grammar: parseProgram()
    Grammar->>Parser: parseStatement()
    Parser->>Grammar: parseSimpleStatement()
    Grammar->>Grammar: parsePrintStmt()
    Grammar->>Tree: Add PrintStmt and STRING_LITERAL nodes
    Parser->>Output: printParseTree(root)
    Parser-->>Main: success + ParseNode** root
```

The important shape produced is:

```text
Program
└── Statement
    └── SimpleStatement
        └── PrintStmt
            ├── PRINT
            ├── LPAREN
            ├── STRING_LITERAL("Hello, World!")
            ├── RPAREN
            └── SEMICOLON
```

The parser marks ownership to `main.c`: `parseSourceFile()` returns the root
through `ParseNode **outRoot`, and `main.c` eventually calls `freeParseTree()`.

## Phase 3: semantic analysis

`main.c` calls `analyzeSemantics()` only when parsing succeeds and a tree exists.

```mermaid
flowchart TD
    A["SemanticAnalyzer starts"] --> B["Open semantic_report.txt"]
    B --> C["Create global scope"]
    C --> D["Hoist/register top-level declarations"]
    D --> E["Traverse Program statements"]
    E --> F["Analyze PrintStmt"]
    F --> G["Analyze string expression"]
    G --> H["Determine type: string"]
    H --> I{"Any semantic errors?"}
    I -->|No| J["Write 0-error summary"]
    I -->|Yes| K["Write diagnostics and summary"]
    J --> L["Return true"]
    K --> M["Return false"]
```

There are no declarations or variables in this sample, so the semantic symbol
table remains empty. The `print` string is type-checked successfully.

## Phase 4: interpretation

Execution occurs only when the lexer, parser, and semantic analyzer all pass.

```mermaid
sequenceDiagram
    participant Main as main.c
    participant Interpreter as interpreter.c
    participant Env as Runtime environment
    participant Tree as ParseNode tree

    Main->>Interpreter: executeProgram(source, parseTree)
    Interpreter->>Env: createEnv(NULL)
    Interpreter->>Tree: registerDeclarations(root)
    Interpreter->>Tree: execStatement(root children)
    Tree-->>Interpreter: PrintStmt node
    Interpreter->>Interpreter: execPrintStmt()
    Interpreter->>Interpreter: Evaluate STRING_LITERAL
    Interpreter->>Interpreter: Convert runtime value to text
    Interpreter-->>Main: true
```

For this sample:

1. `executeProgram()` creates a global runtime environment.
2. `registerDeclarations()` finds no functions, states, or react blocks.
3. `execStatement()` identifies the `Statement -> PrintStmt` node.
4. `execPrintStmt()` evaluates the child string expression.
5. The result becomes a string `Value`, and its text is printed.

## Final status and cleanup

```mermaid
flowchart LR
    A["Lexer status = 0"] --> D["Build success"]
    B["Parser status = 0"] --> D
    C["Semantic status = 0"] --> D
    D --> E["Execute program"]
    E --> F["Runtime status = 0"]
    F --> G["freeParseTree(parseTree)"]
    G --> H["main() returns 0"]

    A2["Any phase fails"] --> I["Skip later phases"]
    I --> J["Build failed"]
    J --> K["freeParseTree(parseTree)"]
    K --> L["main() returns 1"]
```

Observed run result:

```text
Lexical analysis complete - 7 tokens generated.
Syntax analysis complete - No syntax errors.
Semantic analysis complete - No semantic errors.
Hello, World!
Program exited cleanly.
Exit status: 0
```

This trace demonstrates the central data handoff:

```text
source text
  -> Token values
  -> symbol_table.txt
  -> SymbolEntry values
  -> ParseNode tree
  -> semantic symbol scopes/types
  -> runtime Value values
  -> console output
```
