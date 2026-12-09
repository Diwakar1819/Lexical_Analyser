#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char symbol;
    size_t line;
    size_t column;
} OpeningDelimiter;

typedef struct {
    const char *source;
    size_t length;
    size_t index;
    size_t line;
    size_t column;
    int failed;
    size_t token_count;
    OpeningDelimiter *delimiters;
    size_t delimiter_count;
    size_t delimiter_capacity;
} Lexer;

typedef struct {
    const char *text;
    const char *category;
} Operator;

static const char *const keywords[] = {
    "auto", "break", "case", "char", "const", "continue", "default",
    "do", "double", "else", "enum", "extern", "float", "for", "goto",
    "if", "inline", "int", "long", "register", "restrict", "return",
    "short", "signed", "sizeof", "static", "struct", "switch",
    "typedef", "union", "unsigned", "void", "volatile", "while",
    "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local"
};

static const Operator operators[] = {
    {"<<=", "Bitwise assignment operator"},
    {">>=", "Bitwise assignment operator"},
    {"...", "Special symbol"},
    {"++", "Increment/decrement operator"},
    {"--", "Increment/decrement operator"},
    {"->", "Member access operator"},
    {"<=", "Relational operator"},
    {">=", "Relational operator"},
    {"==", "Relational operator"},
    {"!=", "Relational operator"},
    {"&&", "Logical operator"},
    {"||", "Logical operator"},
    {"<<", "Bitwise operator"},
    {">>", "Bitwise operator"},
    {"+=", "Arithmetic assignment operator"},
    {"-=", "Arithmetic assignment operator"},
    {"*=", "Arithmetic assignment operator"},
    {"/=", "Arithmetic assignment operator"},
    {"%=", "Arithmetic assignment operator"},
    {"&=", "Bitwise assignment operator"},
    {"^=", "Bitwise assignment operator"},
    {"|=", "Bitwise assignment operator"},
    {"=", "Assignment operator"},
    {"+", "Arithmetic operator"},
    {"-", "Arithmetic operator"},
    {"*", "Arithmetic operator"},
    {"/", "Arithmetic operator"},
    {"%", "Arithmetic operator"},
    {"<", "Relational operator"},
    {">", "Relational operator"},
    {"!", "Logical operator"},
    {"&", "Bitwise operator"},
    {"|", "Bitwise operator"},
    {"^", "Bitwise operator"},
    {"~", "Bitwise operator"},
    {".", "Member access operator"},
    {"?", "Conditional operator"},
    {":", "Conditional operator"}
};

static void advance(Lexer *lexer)
{
    if (lexer->source[lexer->index] == '\n') {
        lexer->line++;
        lexer->column = 1;
    } else {
        lexer->column++;
    }
    lexer->index++;
}

static int is_at_end(const Lexer *lexer)
{
    return lexer->index >= lexer->length;
}

static char current(const Lexer *lexer)
{
    return is_at_end(lexer) ? '\0' : lexer->source[lexer->index];
}

static char peek(const Lexer *lexer, size_t offset)
{
    size_t position = lexer->index + offset;
    return position >= lexer->length ? '\0' : lexer->source[position];
}

static void format_lexeme(const char *text, size_t length, char *output,
                          size_t width)
{
    size_t input = 0;
    size_t written = 0;

    while (input < length && written < width) {
        char first;
        char second = '\0';

        switch (text[input]) {
        case '\n':
            first = '\\';
            second = 'n';
            break;
        case '\r':
            first = '\\';
            second = 'r';
            break;
        case '\t':
            first = '\\';
            second = 't';
            break;
        default:
            first = isprint((unsigned char)text[input]) ? text[input] : '?';
            break;
        }
        if (second != '\0' && written + 2 > width) {
            break;
        }
        output[written++] = first;
        if (second != '\0') {
            output[written++] = second;
        }
        input++;
    }

    if (input < length && width >= 3) {
        output[width - 3] = '.';
        output[width - 2] = '.';
        output[width - 1] = '.';
        written = width;
    }
    output[written] = '\0';
}

static void print_token(Lexer *lexer, size_t start, size_t length,
                        size_t line, size_t column, const char *category)
{
    char lexeme[25];
    char location[32];

    format_lexeme(lexer->source + start, length, lexeme, sizeof(lexeme) - 1);
    snprintf(location, sizeof(location), "%zu:%zu", line, column);
    printf("| %-4zu | %-24s | %-30s | %-13s |\n",
           ++lexer->token_count, lexeme, category, location);
}

static void print_table_header(void)
{
    puts("+------+--------------------------+--------------------------------+---------------+");
    puts("|  #   | TOKEN                    | CATEGORY                       | LOCATION      |");
    puts("+------+--------------------------+--------------------------------+---------------+");
}

static void print_table_footer(const Lexer *lexer)
{
    puts("+------+--------------------------+--------------------------------+---------------+");
    if (lexer->failed) {
        printf("Scan finished with errors. Tokens found: %zu\n",
               lexer->token_count);
    } else {
        printf("Scan completed successfully. Tokens found: %zu\n",
               lexer->token_count);
    }
}

static void report_error(Lexer *lexer, size_t line, size_t column,
                         const char *message)
{
    fprintf(stderr, "Error at line %zu, column %zu: %s\n",
            line, column, message);
    lexer->failed = 1;
}

static int is_identifier_start(char c)
{
    return isalpha((unsigned char)c) || c == '_';
}

static int is_identifier_part(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static int is_keyword(const char *text, size_t length)
{
    size_t i;

    for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++) {
        if (strlen(keywords[i]) == length &&
            strncmp(text, keywords[i], length) == 0) {
            return 1;
        }
    }
    return 0;
}

static void scan_identifier(Lexer *lexer)
{
    size_t start = lexer->index;
    size_t line = lexer->line;
    size_t column = lexer->column;
    const char *category;

    while (is_identifier_part(current(lexer))) {
        advance(lexer);
    }
    category = is_keyword(lexer->source + start, lexer->index - start)
                   ? "Keyword"
                   : "Identifier";
    print_token(lexer, start, lexer->index - start, line, column, category);
}

static void scan_number(Lexer *lexer)
{
    size_t start = lexer->index;
    size_t line = lexer->line;
    size_t column = lexer->column;
    int is_hex = current(lexer) == '0' &&
                 (peek(lexer, 1) == 'x' || peek(lexer, 1) == 'X');
    int is_float = current(lexer) == '.';
    int has_digits = 0;
    int malformed = 0;

    if (is_hex) {
        advance(lexer);
        advance(lexer);
        while (isxdigit((unsigned char)current(lexer))) {
            has_digits = 1;
            advance(lexer);
        }
        if (current(lexer) == '.') {
            is_float = 1;
            advance(lexer);
            while (isxdigit((unsigned char)current(lexer))) {
                has_digits = 1;
                advance(lexer);
            }
        }
        if (!has_digits) {
            malformed = 1;
        }
        if (current(lexer) == 'p' || current(lexer) == 'P') {
            int exponent_digits = 0;
            is_float = 1;
            advance(lexer);
            if (current(lexer) == '+' || current(lexer) == '-') {
                advance(lexer);
            }
            while (isdigit((unsigned char)current(lexer))) {
                exponent_digits = 1;
                advance(lexer);
            }
            if (!exponent_digits) {
                malformed = 1;
            }
        } else if (is_float) {
            malformed = 1;
        }
    } else {
        while (isdigit((unsigned char)current(lexer))) {
            has_digits = 1;
            advance(lexer);
        }
        if (current(lexer) == '.') {
            is_float = 1;
            advance(lexer);
            while (isdigit((unsigned char)current(lexer))) {
                has_digits = 1;
                advance(lexer);
            }
        }
        if (current(lexer) == 'e' || current(lexer) == 'E') {
            int exponent_digits = 0;
            is_float = 1;
            advance(lexer);
            if (current(lexer) == '+' || current(lexer) == '-') {
                advance(lexer);
            }
            while (isdigit((unsigned char)current(lexer))) {
                exponent_digits = 1;
                advance(lexer);
            }
            if (!exponent_digits) {
                malformed = 1;
            }
        }
    }

    if (is_float) {
        while (current(lexer) == 'f' || current(lexer) == 'F' ||
               current(lexer) == 'l' || current(lexer) == 'L') {
            advance(lexer);
        }
    } else {
        while (current(lexer) == 'u' || current(lexer) == 'U' ||
               current(lexer) == 'l' || current(lexer) == 'L') {
            advance(lexer);
        }
    }

    if (malformed) {
        report_error(lexer, line, column, "malformed numeric constant");
        print_token(lexer, start, lexer->index - start, line, column,
                    "Invalid numeric constant");
    } else {
        print_token(lexer, start, lexer->index - start, line, column,
                    "Numeric constant");
    }
}

static void scan_quoted_literal(Lexer *lexer, char quote,
                                const char *category)
{
    size_t start = lexer->index;
    size_t line = lexer->line;
    size_t column = lexer->column;
    int terminated = 0;

    advance(lexer);
    while (!is_at_end(lexer)) {
        if (current(lexer) == quote) {
            advance(lexer);
            terminated = 1;
            break;
        }
        if (current(lexer) == '\n' || current(lexer) == '\r') {
            break;
        }
        if (current(lexer) == '\\') {
            advance(lexer);
            if (!is_at_end(lexer) && current(lexer) != '\n' &&
                current(lexer) != '\r') {
                advance(lexer);
            }
        } else {
            advance(lexer);
        }
    }

    if (!terminated) {
        report_error(lexer, line, column, "unterminated quoted constant");
        print_token(lexer, start, lexer->index - start, line, column,
                    "Invalid quoted constant");
    } else {
        print_token(lexer, start, lexer->index - start, line, column,
                    category);
    }
}

static void push_delimiter(Lexer *lexer, char symbol, size_t line,
                           size_t column)
{
    OpeningDelimiter *resized;
    size_t capacity;

    if (lexer->delimiter_count == lexer->delimiter_capacity) {
        capacity = lexer->delimiter_capacity == 0
                       ? 16
                       : lexer->delimiter_capacity * 2;
        resized = realloc(lexer->delimiters,
                          capacity * sizeof(*lexer->delimiters));
        if (resized == NULL) {
            fprintf(stderr, "Error: unable to allocate delimiter stack\n");
            lexer->failed = 1;
            return;
        }
        lexer->delimiters = resized;
        lexer->delimiter_capacity = capacity;
    }
    lexer->delimiters[lexer->delimiter_count].symbol = symbol;
    lexer->delimiters[lexer->delimiter_count].line = line;
    lexer->delimiters[lexer->delimiter_count].column = column;
    lexer->delimiter_count++;
}

static char matching_opening(char closing)
{
    switch (closing) {
    case ')':
        return '(';
    case ']':
        return '[';
    case '}':
        return '{';
    default:
        return '\0';
    }
}

static int is_delimiter(char c)
{
    return c == '(' || c == ')' || c == '[' || c == ']' ||
           c == '{' || c == '}' || c == ';' || c == ',';
}

static int is_preprocessor_start(const Lexer *lexer)
{
    size_t position = lexer->index;

    while (position > 0 && lexer->source[position - 1] != '\n') {
        position--;
    }
    while (position < lexer->index &&
           isspace((unsigned char)lexer->source[position])) {
        position++;
    }
    return position == lexer->index && current(lexer) == '#';
}

static void scan_operator_or_symbol(Lexer *lexer)
{
    size_t i;
    size_t start = lexer->index;
    size_t line = lexer->line;
    size_t column = lexer->column;

    for (i = 0; i < sizeof(operators) / sizeof(operators[0]); i++) {
        size_t length = strlen(operators[i].text);
        if (lexer->index + length <= lexer->length &&
            strncmp(lexer->source + lexer->index,
                    operators[i].text, length) == 0) {
            while (length-- > 0) {
                advance(lexer);
            }
            print_token(lexer, start, lexer->index - start, line, column,
                        operators[i].category);
            return;
        }
    }

    if (is_delimiter(current(lexer))) {
        char symbol = current(lexer);
        advance(lexer);
        print_token(lexer, start, 1, line, column,
                    "Delimiter / special symbol");
        if (symbol == '(' || symbol == '[' || symbol == '{') {
            push_delimiter(lexer, symbol, line, column);
        } else if (symbol == ')' || symbol == ']' || symbol == '}') {
            char expected = matching_opening(symbol);
            if (lexer->delimiter_count == 0) {
                report_error(lexer, line, column,
                             "closing delimiter has no matching opener");
            } else if (lexer->delimiters[lexer->delimiter_count - 1].symbol
                       != expected) {
                report_error(lexer, line, column,
                             "closing delimiter does not match the latest opener");
                lexer->delimiter_count--;
            } else {
                lexer->delimiter_count--;
            }
        }
        return;
    }

    report_error(lexer, line, column, "unsupported character");
    print_token(lexer, start, 1, line, column, "Invalid token");
    advance(lexer);
}

static void scan_preprocessor_line(Lexer *lexer)
{
    size_t start = lexer->index;
    size_t line = lexer->line;
    size_t column = lexer->column;

    while (!is_at_end(lexer)) {
        if (current(lexer) == '\\' && peek(lexer, 1) == '\n') {
            advance(lexer);
            advance(lexer);
        } else if (current(lexer) == '\n') {
            break;
        } else {
            advance(lexer);
        }
    }
    print_token(lexer, start, lexer->index - start, line, column,
                "Preprocessor directive");
}

static void scan(Lexer *lexer)
{
    while (!is_at_end(lexer)) {
        size_t line;
        size_t column;

        if (isspace((unsigned char)current(lexer))) {
            advance(lexer);
            continue;
        }

        if (is_preprocessor_start(lexer)) {
            scan_preprocessor_line(lexer);
            continue;
        }

        if (current(lexer) == '/' && peek(lexer, 1) == '/') {
            while (!is_at_end(lexer) && current(lexer) != '\n') {
                advance(lexer);
            }
            continue;
        }

        if (current(lexer) == '/' && peek(lexer, 1) == '*') {
            line = lexer->line;
            column = lexer->column;
            advance(lexer);
            advance(lexer);
            while (!is_at_end(lexer) &&
                   !(current(lexer) == '*' && peek(lexer, 1) == '/')) {
                advance(lexer);
            }
            if (is_at_end(lexer)) {
                report_error(lexer, line, column, "unterminated block comment");
            } else {
                advance(lexer);
                advance(lexer);
            }
            continue;
        }

        if (is_identifier_start(current(lexer))) {
            scan_identifier(lexer);
            continue;
        }

        if (isdigit((unsigned char)current(lexer)) ||
            (current(lexer) == '.' &&
             isdigit((unsigned char)peek(lexer, 1)))) {
            scan_number(lexer);
            continue;
        }

        if (current(lexer) == '"') {
            scan_quoted_literal(lexer, '"', "String constant");
            continue;
        }

        if (current(lexer) == '\'') {
            scan_quoted_literal(lexer, '\'', "Character constant");
            continue;
        }

        scan_operator_or_symbol(lexer);
    }

    while (lexer->delimiter_count > 0) {
        OpeningDelimiter opening =
            lexer->delimiters[--lexer->delimiter_count];
        char message[80];
        snprintf(message, sizeof(message),
                 "opening '%c' has no matching closing delimiter",
                 opening.symbol);
        report_error(lexer, opening.line, opening.column, message);
    }
}

static char *read_file(const char *path, size_t *length)
{
    FILE *file = fopen(path, "rb");
    char *buffer;
    long file_size;
    size_t bytes_read;

    if (file == NULL) {
        perror(path);
        return NULL;
    }
    if (fseek(file, 0, SEEK_END) != 0 ||
        (file_size = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0) {
        fprintf(stderr, "Error: unable to determine the size of '%s'\n", path);
        fclose(file);
        return NULL;
    }

    buffer = malloc((size_t)file_size + 1);
    if (buffer == NULL) {
        fprintf(stderr, "Error: unable to allocate memory for '%s'\n", path);
        fclose(file);
        return NULL;
    }
    bytes_read = fread(buffer, 1, (size_t)file_size, file);
    if (bytes_read != (size_t)file_size) {
        fprintf(stderr, "Error: unable to read '%s'\n", path);
        free(buffer);
        fclose(file);
        return NULL;
    }
    if (fclose(file) != 0) {
        fprintf(stderr, "Error: unable to close '%s'\n", path);
        free(buffer);
        return NULL;
    }

    buffer[bytes_read] = '\0';
    *length = bytes_read;
    return buffer;
}

int main(int argc, char *argv[])
{
    Lexer lexer = {0};
    char *source;
    size_t length;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <source.c>\n", argv[0]);
        return EXIT_FAILURE;
    }

    source = read_file(argv[1], &length);
    if (source == NULL) {
        return EXIT_FAILURE;
    }

    lexer.source = source;
    lexer.length = length;
    lexer.line = 1;
    lexer.column = 1;
    print_table_header();
    scan(&lexer);
    print_table_footer(&lexer);

    free(lexer.delimiters);
    free(source);
    return lexer.failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
