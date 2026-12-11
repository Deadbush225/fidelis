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
