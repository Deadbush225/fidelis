#include <stdio.h>       // Provides input/output and formatted text helpers.
#include <string.h>      // Provides string comparison and search helpers.
#include "lexer.h"       // Defines tokens and the lexical-analysis functions.
#include "helper.h"      // Defines shared paths, colors, and display helpers.
#include "syntax.h"      // Defines the parse-tree types and syntax parser.
#include "semantic.h"    // Defines semantic validation for the parse tree.
#include "interpreter.h" // Defines runtime execution of a valid program.

#ifdef _WIN32
    #include <direct.h> // Loads the Windows directory-creation API.
    #define MKDIR(dir) _mkdir(dir) // Maps MKDIR to Windows _mkdir.
#else
    #include <sys/stat.h> // Loads POSIX directory-creation types and APIs.
    #define MKDIR(dir) mkdir(dir, 0755) // Maps MKDIR to mkdir with owner permissions.
#endif

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================
static int runLexer(const char *inputFileName, const char *symbolTableFilePath, bool checkMode); // Declares the tokenization phase.
static int runParser(const char *inputFileName, const char *symbolTableFilePath, const char *parseOutputPath, ParseNode **outRoot, bool checkMode); // Declares the syntax-analysis phase.
// ============================================================================
// MAIN - Entry point
// ============================================================================
// Usage: fidelis.exe <input.fdls>
//
// Phase 1: Lexical Analysis - produces symbol_table.txt
// Phase 2: Syntax Analysis (Recursive Descent Parsing) - produces parse_tree.txt
// Phase 3: Semantic Analysis - produces semantic_report.txt
// Phase 4: Interpretation - executes the program
// ============================================================================
int main(int argc, char *argv[]) {
    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       PHASE 0: ARGUMENT VALIDATION
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    bool checkMode = false; // Starts with normal build-and-run mode.
    const char *inputFileName = NULL; // Records the source file until it is found.

    for (int i = 1; i < argc; i++) { // Checks each argument after the program name.
        if (strcmp(argv[i], "--check") == 0) { // Detects the check-only flag.
            checkMode = true; // Disables reports and code execution.
        } else if (inputFileName == NULL) { // Stores the first argument that is not a flag.
            inputFileName = argv[i]; // Keeps the source-file path.
        }
    } // Ends command-line argument scanning.

    if (!checkMode) { // Prints normal-mode branding only.
        printf(CLR_CYAN "====================== FIDELIS COMPILER =======================" CLR_RESET "\n"); // Prints the title border.
        printf("  " CLR_DIM "Lexical, Syntax & Semantic Analysis with an Interpreter" CLR_RESET "\n"); // Prints the compiler description.
        printf(CLR_CYAN "===============================================================" CLR_RESET "\n"); // Prints the closing border.
    }

    if (inputFileName == NULL) { // Handles a missing source-file argument.
        fprintf(stderr, CLR_RED "No input file specified. Please provide a .fdls file as an argument." CLR_RESET "\n"); // Reports the missing file.
        fprintf(stderr, "Usage: %s [--check] <input_file.fdls>\n", argv[0]); // Shows the accepted command format.
        return 1; // Stops with a failure status.
    }

    // Validate file extension
    const char *ext = strrchr(inputFileName, '.'); // Finds the final dot in the file name.
    if (ext == NULL || strcmp(ext, ".fdls") != 0) { // Rejects missing or wrong extensions.
        fprintf(stderr, CLR_RED "Invalid file extension. Please use a .fdls file." CLR_RESET "\n"); // Explains the accepted format.
        return 1; // Stops before opening invalid input.
    }

    // Output paths: temp directory in --check mode, outputs/ in normal mode
    char symbolTableFilePath[512] = {0}; // Allocates the symbol-table report path.
    char parseOutputPath[512]     = {0}; // Allocates the parse-tree report path.
    char semanticOutputPath[512]  = {0}; // Allocates the semantic-report path.

    const char *parseArg    = NULL; // Leaves parser output disabled in check mode.
    const char *semanticArg = NULL; // Leaves semantic output disabled in check mode.

    if (checkMode) { // Configures temporary check-mode output.
        makeTempPath(symbolTableFilePath, sizeof(symbolTableFilePath), "symbol_table.txt"); // Places the temporary symbol table.
    } else {
        MKDIR("outputs"); // Creates the reports directory if it does not exist.
        snprintf(symbolTableFilePath, sizeof(symbolTableFilePath), "outputs/symbol_table.txt"); // Sets the symbol-table path.
        snprintf(parseOutputPath,     sizeof(parseOutputPath),     "outputs/parse_tree.txt"); // Sets the parse-tree path.
        snprintf(semanticOutputPath,  sizeof(semanticOutputPath),  "outputs/semantic_report.txt"); // Sets the semantic-report path.
        parseArg    = parseOutputPath; // Enables parse-tree file output.
        semanticArg = semanticOutputPath; // Enables semantic-report file output.
    }

    // Track per-phase results: 0 = PASS, 1 = FAIL, -1 = SKIPPED
    int lexResult      = -1; // Initializes lexical status as skipped.
    int parseResult    = -1; // Initializes syntax status as skipped.
    int semanticResult = -1; // Initializes semantic status as skipped.
    int execResult     = -1; // Initializes execution status as skipped.
    ParseNode *parseTree = NULL; // Starts with no syntax tree.

    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       PHASE 1: LEXICAL ANALYSIS
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    if (!checkMode) printPhaseHeader("PHASE 1: LEXICAL ANALYSIS"); // Displays the lexer phase in normal mode.

    lexResult = runLexer(inputFileName, symbolTableFilePath, checkMode); // Runs tokenization and stores its result.
    if (lexResult != 0) { // Stops later phases if lexical analysis failed.
        goto summary; // Jumps directly to the build summary.
    }

    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       PHASE 2: SYNTAX ANALYSIS (RECURSIVE DESCENT PARSING)
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    if (!checkMode) printPhaseHeader("PHASE 2: SYNTAX ANALYSIS (Recursive Descent Parser)"); // Displays the parser phase.

    parseResult = runParser(inputFileName, symbolTableFilePath, parseArg, &parseTree, checkMode); // Parses tokens and builds the tree.

    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       PHASE 3: SEMANTIC ANALYSIS
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    if (parseResult == 0 && parseTree != NULL) { // Runs semantics only after a valid parse.
        if (!checkMode) printPhaseHeader("PHASE 3: SEMANTIC ANALYSIS"); // Displays the semantic phase.

        bool semOk = analyzeSemantics(inputFileName, parseTree, semanticArg); // Checks types and declarations in the tree.
        semanticResult = semOk ? 0 : 1; // Converts semantic success to the phase status.

        if (!checkMode) { // Prints semantic details only in normal mode.
            if (semOk) { // Handles semantic success.
                printf("  " CLR_GREEN "[OK] Semantic analysis complete - No semantic errors." CLR_RESET "\n"); // Reports no semantic errors.
            } else {
                printf("  " CLR_RED "[ERR] Semantic analysis complete - Errors detected." CLR_RESET "\n"); // Reports semantic errors.
            }
            printf("  Semantic report written to: " CLR_DIM "%s" CLR_RESET "\n", semanticOutputPath); // Names the report location.
        }
    }

summary:
    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       BUILD SUMMARY
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    if (!checkMode) { // Shows build information only in normal mode.
        printPhaseHeader("BUILD SUMMARY"); // Prints the summary heading.
        printf("  " CLR_YELLOW "Input file:     " CLR_RESET "%s\n", inputFileName); // Prints the source path.
        printf("  " CLR_YELLOW "Symbol table:   " CLR_RESET CLR_DIM "%s" CLR_RESET "\n", symbolTableFilePath); // Prints the symbol-table path.
        // printf("  " CLR_YELLOW "Transition log: " CLR_RESET CLR_DIM "%s" CLR_RESET "\n", transitionTraceOutputPath); // Transition logging is not currently displayed.
        printf("  " CLR_YELLOW "Parse tree:     " CLR_RESET CLR_DIM "%s" CLR_RESET "\n", parseOutputPath); // Prints the parse-tree path.
        printf("  " CLR_YELLOW "Semantic rep.:  " CLR_RESET CLR_DIM "%s" CLR_RESET "\n\n", semanticOutputPath); // Prints the semantic-report path.

        printf("  Phase 1 (Lexer):    %s\n", phaseBadge(lexResult)); // Displays the lexer pass/fail badge.
        printf("  Phase 2 (Syntax):   %s\n", phaseBadge(parseResult)); // Displays the syntax pass/fail badge.
        printf("  Phase 3 (Semantic): %s\n", phaseBadge(semanticResult)); // Displays the semantic pass/fail badge.

        if (lexResult == 0 && parseResult == 0 && semanticResult == 0) { // Checks that every build phase succeeded.
            printf("\n  " CLR_GREEN "[OK] BUILD SUCCESSFUL - Ready for execution." CLR_RESET "\n"); // Announces that execution may proceed.
        } else { // Handles one or more failed or skipped phases.
            printf("\n  " CLR_RED "[ERR] BUILD FAILED - Execution skipped." CLR_RESET "\n"); // Announces that execution is blocked.
        }
        printf(CLR_CYAN "===============================================================" CLR_RESET "\n"); // Prints the summary border.
    }

    /* ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
       PHASE 4: EXECUTION (INTERPRETER)
       ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━ */
    if (!checkMode && lexResult == 0 && parseResult == 0 && semanticResult == 0 && parseTree != NULL) { // Executes only a valid build outside check mode.
        printPhaseHeader("PHASE 4: EXECUTION"); // Displays the interpreter phase.

        bool execOk = executeProgram(inputFileName, parseTree); // Runs statements and evaluates expressions.
        execResult = execOk ? 0 : 1; // Stores success or runtime failure.

        printf("\n" CLR_CYAN "===============================================================" CLR_RESET "\n"); // Prints the execution-result border.
        if (execOk) { // Handles clean interpreter completion.
            printf("  " CLR_GREEN "[OK] Program exited cleanly." CLR_RESET "\n"); // Reports successful execution.
        } else { // Handles an interpreter failure.
            printf("  " CLR_RED "[ERR] Program terminated with a runtime error." CLR_RESET "\n"); // Reports the runtime error.
        }
        printf(CLR_CYAN "===============================================================" CLR_RESET "\n"); // Prints the closing border.
    }

    freeParseTree(parseTree); // Releases every node in the parse tree.

    if (checkMode) { // Cleans up temporary check-mode reports.
        remove(symbolTableFilePath); // Deletes the temporary symbol table.
        remove(parseOutputPath); // Deletes any temporary parse-tree file.
        remove(semanticOutputPath); // Deletes any temporary semantic report.
    }

    bool buildOk = (lexResult == 0 && parseResult == 0 && semanticResult == 0); // Determines whether the build phases passed.
    return (buildOk && (checkMode || execResult == 0)) ? 0 : 1; // Returns success in check mode or after clean execution.
}

// ============================================================================
// runLexer - Phase 1: Tokenize the input .fdls file
// ============================================================================
static int runLexer(const char *inputFileName, const char *symbolTableFilePath, bool checkMode) {
    if (!checkMode) { // Prints lexer details only in normal mode.
        printf("  Processing file: %s\n\n", inputFileName); // Identifies the source being scanned.
    }

    // Open the input file for reading
    FILE *inputFileHandle = fopen(inputFileName, "r"); // Opens the source as text for reading.
    if (!inputFileHandle) { // Handles an inaccessible or missing source.
        printf("Error opening file: %s\n", inputFileName); // Reports the failed input path.
        return 1; // Returns lexical failure.
    }

    // Open/Create the symbol table output file
    FILE *output = fopen(symbolTableFilePath, "w+"); // Creates a writable symbol-table report.
    if (!output) { // Handles failure to create the report.
        printf("Error opening output file: %s\n", symbolTableFilePath); // Reports the output path.
        fclose(inputFileHandle); // Closes the already-open input file.
        return 1; // Returns lexer setup failure.
    }

    // Write symbol table header
    fprintf(output, "%-6s | %-6s | %-32s | %-50s |\n", // Writes the symbol-table column labels.
            "LINE", "COL", // Labels line and column numbers.
            "           TOKEN TYPE", // Labels the token category.
            "                    LEXEME"); // Labels the original text.
    fprintf(output, "=======|========|" // Writes the first table-divider segment.
                    "==================================|" // Writes the token-type divider segment.
                    "====================================================|\n"); // Writes the lexeme-divider segment.

    resetLexerPosition(); // Restarts lexer position counters for this run.

    // Tokenize the input file
    Token t; // Stores one token and its source position.
    int tokenCount = 0; // Counts tokens written to the report.
    do { // Reads at least one token and continues through EOF.
        t = getNextToken(inputFileHandle, NULL); // Scans the next token from the source.
        const char *tokenType = getTokenTypeName(t.type); // Converts the token enum to text.
        char *lexeme = escapedLexeme(t.lexeme); // Escapes special characters for safe display.

        if (lexeme == NULL) { // Handles lexeme formatting allocation failure.
            printf("Error allocating escaped lexeme\n"); // Reports the allocation error.
            fclose(inputFileHandle); // Closes the source file.
            fclose(output); // Closes the symbol-table file.
            return 1; // Returns lexical failure.
        }

        printSymbolTableRow(output, t.line, t.column, tokenType, lexeme, t.transitions); // Writes one token row.
        tokenCount++; // Increments the generated-token count.
        free(lexeme); // Releases the escaped lexeme text.
    } while (t.type != TOKEN_EOF); // Stops after the end-of-file token is recorded.

    printf("  Lexical analysis complete - %d tokens generated.\n", tokenCount); // Reports token count.
    printf("  Output written to: %s\n", symbolTableFilePath); // Reports the symbol-table path.

    fclose(inputFileHandle); // Closes the source file.
    fclose(output); // Flushes and closes the symbol-table file.
    return 0; // Reports lexical success.
}

// ============================================================================
// runParser - Phase 2: Recursive Descent Parsing of the symbol table
// ============================================================================
static int runParser(const char *inputFileName, const char *symbolTableFilePath,
                     const char *parseOutputPath, ParseNode **outRoot, bool checkMode) {
    if (!checkMode) { // Prints parser details only in normal mode.
        printf("Parsing symbol table: %s\n\n", symbolTableFilePath); // Identifies the token data being parsed.
    }

    bool success = parseSourceFile(inputFileName, symbolTableFilePath,
                                   parseOutputPath, outRoot, checkMode); // Builds the syntax tree from the source.

    if (!checkMode) { // Prints parser results only in normal mode.
        if (success) { // Handles successful parsing.
            printf("  " CLR_GREEN "[OK] Syntax analysis complete - No syntax errors." CLR_RESET "\n"); // Reports valid syntax.
        } else { // Handles parsing failure.
            printf("  " CLR_RED "[ERR] Syntax analysis complete - Errors detected." CLR_RESET "\n"); // Reports syntax errors.
        }
        printf("  Parse tree written to: " CLR_DIM "%s" CLR_RESET "\n", parseOutputPath); // Names the parse-tree report.
    }
    return success ? 0 : 1; // Converts parser success into a numeric status.
}