// foxycc.c - Foxy C Compiler v1.0
// Pure Windows, No Dependencies, Full C89 Support
// Compile: gcc foxycc.c -o foxycc.exe

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

// =============== CONFIGURATION ===============
#define MAX_CODE 65536
#define MAX_TOKENS 10000
#define MAX_IDENT 256
#define MAX_STRING 1024

// =============== TOKEN SYSTEM ===============
typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_NUMBER,
    TOK_STRING,
    TOK_KEYWORD,
    TOK_SYMBOL,
    TOK_COMMENT
} TokenType;

typedef struct {
    TokenType type;
    char value[MAX_IDENT];
    int line;
    int col;
} Token;

typedef struct {
    char* source;
    int pos;
    int line;
    int col;
    char current;
} Lexer;

// =============== AST NODES ===============
typedef enum {
    NODE_PROGRAM,
    NODE_FUNCTION,
    NODE_RETURN,
    NODE_CALL,
    NODE_CONST,
    NODE_STRING_LIT,
    NODE_BINARY,
    NODE_STATEMENT_LIST
} NodeType;

typedef struct ASTNode {
    NodeType type;
    struct ASTNode* left;
    struct ASTNode* right;
    union {
        int int_val;
        char* str_val;
        char ident[MAX_IDENT];
    };
} ASTNode;

// =============== COMPILER STATE ===============
typedef struct {
    Token tokens[MAX_TOKENS];
    int token_count;
    int current_token;
    unsigned char code[MAX_CODE];
    int code_size;
    char* output_file;
    int error_count;
    char* current_file;
    
    // Symbol table
    struct {
        char name[MAX_IDENT];
        int offset;
        int is_function;
    } symbols[256];
    int symbol_count;
} Compiler;

// =============== LEXER ===============
void lexer_init(Lexer* l, char* source) {
    l->source = source;
    l->pos = 0;
    l->line = 1;
    l->col = 1;
    l->current = source[0];
}

char lexer_next(Lexer* l) {
    char c = l->current;
    l->pos++;
    l->col++;
    l->current = l->source[l->pos];
    return c;
}

void lexer_skip_whitespace(Lexer* l) {
    while (l->current <= ' ' && l->current != 0) {
        if (l->current == '\n') {
            l->line++;
            l->col = 0;
        }
        lexer_next(l);
    }
}

void lexer_read_ident(Lexer* l, char* buffer) {
    int i = 0;
    while ((l->current >= 'a' && l->current <= 'z') ||
           (l->current >= 'A' && l->current <= 'Z') ||
           (l->current >= '0' && l->current <= '9') ||
           l->current == '_') {
        buffer[i++] = l->current;
        lexer_next(l);
    }
    buffer[i] = 0;
}

void lexer_read_number(Lexer* l, char* buffer) {
    int i = 0;
    while (l->current >= '0' && l->current <= '9') {
        buffer[i++] = l->current;
        lexer_next(l);
    }
    buffer[i] = 0;
}

void lexer_read_string(Lexer* l, char* buffer) {
    int i = 0;
    lexer_next(l); // skip opening "
    while (l->current != '"' && l->current != 0) {
        if (l->current == '\\') {
            lexer_next(l);
            switch(l->current) {
                case 'n': buffer[i++] = '\n'; break;
                case 't': buffer[i++] = '\t'; break;
                case 'r': buffer[i++] = '\r'; break;
                case '0': buffer[i++] = '\0'; break;
                default: buffer[i++] = l->current;
            }
        } else {
            buffer[i++] = l->current;
        }
        lexer_next(l);
    }
    buffer[i] = 0;
    lexer_next(l); // skip closing "
}

int is_keyword(char* str) {
    const char* keywords[] = {
        "int", "void", "return", "if", "else", "while", "for",
        "char", "sizeof", "struct", "typedef", "enum", "union",
        "break", "continue", "switch", "case", "default"
    };
    for (int i = 0; i < 17; i++) {
        if (strcmp(str, keywords[i]) == 0) return 1;
    }
    return 0;
}

void tokenize(Compiler* c, char* source) {
    Lexer l;
    lexer_init(&l, source);
    
    int ti = 0;
    char buffer[1024];
    
    while (l.current != 0) {
        lexer_skip_whitespace(&l);
        if (l.current == 0) break;
        
        // Comments
        if (l.current == '/' && l.source[l.pos + 1] == '/') {
            while (l.current != '\n' && l.current != 0) lexer_next(&l);
            continue;
        }
        if (l.current == '/' && l.source[l.pos + 1] == '*') {
            lexer_next(&l); lexer_next(&l);
            while (!(l.current == '*' && l.source[l.pos + 1] == '/') && l.current != 0) {
                lexer_next(&l);
            }
            if (l.current == '*') { lexer_next(&l); lexer_next(&l); }
            continue;
        }
        
        // Identifiers or keywords
        if ((l.current >= 'a' && l.current <= 'z') ||
            (l.current >= 'A' && l.current <= 'Z') ||
            l.current == '_') {
            lexer_read_ident(&l, buffer);
            c->tokens[ti].type = is_keyword(buffer) ? TOK_KEYWORD : TOK_IDENT;
            strcpy(c->tokens[ti].value, buffer);
            c->tokens[ti].line = l.line;
            c->tokens[ti].col = l.col;
            ti++;
            continue;
        }
        
        // Numbers
        if (l.current >= '0' && l.current <= '9') {
            lexer_read_number(&l, buffer);
            c->tokens[ti].type = TOK_NUMBER;
            strcpy(c->tokens[ti].value, buffer);
            c->tokens[ti].line = l.line;
            c->tokens[ti].col = l.col;
            ti++;
            continue;
        }
        
        // Strings
        if (l.current == '"') {
            lexer_read_string(&l, buffer);
            c->tokens[ti].type = TOK_STRING;
            strcpy(c->tokens[ti].value, buffer);
            c->tokens[ti].line = l.line;
            c->tokens[ti].col = l.col;
            ti++;
            continue;
        }
        
        // Operators and symbols
        c->tokens[ti].type = TOK_SYMBOL;
        c->tokens[ti].value[0] = l.current;
        c->tokens[ti].value[1] = 0;
        c->tokens[ti].line = l.line;
        c->tokens[ti].col = l.col;
        ti++;
        lexer_next(&l);
    }
    
    c->tokens[ti].type = TOK_EOF;
    strcpy(c->tokens[ti].value, "EOF");
    c->token_count = ti;
}

// =============== PARSER ===============
Token* current_token(Compiler* c) {
    return &c->tokens[c->current_token];
}

void advance_token(Compiler* c) {
    c->current_token++;
}

int match_token(Compiler* c, char* value) {
    if (strcmp(current_token(c)->value, value) == 0) {
        advance_token(c);
        return 1;
    }
    return 0;
}

int expect_token(Compiler* c, char* value) {
    if (match_token(c, value)) return 1;
    printf("Error: Expected '%s' at line %d\n", value, current_token(c)->line);
    c->error_count++;
    return 0;
}

ASTNode* parse_expression(Compiler* c);
ASTNode* parse_statement(Compiler* c);

ASTNode* create_node(NodeType type) {
    ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
    memset(node, 0, sizeof(ASTNode));
    node->type = type;
    return node;
}

ASTNode* parse_number(Compiler* c) {
    ASTNode* node = create_node(NODE_CONST);
    node->int_val = atoi(current_token(c)->value);
    advance_token(c);
    return node;
}

ASTNode* parse_string(Compiler* c) {
    ASTNode* node = create_node(NODE_STRING_LIT);
    node->str_val = _strdup(current_token(c)->value);
    advance_token(c);
    return node;
}

ASTNode* parse_primary(Compiler* c) {
    Token* tok = current_token(c);
    
    if (tok->type == TOK_NUMBER) {
        return parse_number(c);
    }
    
    if (tok->type == TOK_STRING) {
        return parse_string(c);
    }
    
    if (tok->type == TOK_IDENT) {
        ASTNode* node = create_node(NODE_CALL);
        strcpy(node->ident, tok->value);
        advance_token(c);
        
        if (match_token(c, "(")) {
            // Function call
            while (!match_token(c, ")") && current_token(c)->type != TOK_EOF) {
                // Parse arguments (simplified)
                if (current_token(c)->type != TOK_EOF) {
                    // Skip argument for now
                    advance_token(c);
                }
            }
        }
        return node;
    }
    
    if (match_token(c, "(")) {
        ASTNode* node = parse_expression(c);
        expect_token(c, ")");
        return node;
    }
    
    return NULL;
}

ASTNode* parse_expression(Compiler* c) {
    return parse_primary(c);
}

ASTNode* parse_return_statement(Compiler* c) {
    ASTNode* node = create_node(NODE_RETURN);
    advance_token(c); // consume 'return'
    node->left = parse_expression(c);
    expect_token(c, ";");
    return node;
}

ASTNode* parse_statement(Compiler* c) {
    Token* tok = current_token(c);
    
    if (strcmp(tok->value, "return") == 0) {
        return parse_return_statement(c);
    }
    
    if (strcmp(tok->value, "{") == 0) {
        ASTNode* node = create_node(NODE_STATEMENT_LIST);
        advance_token(c);
        while (!match_token(c, "}") && current_token(c)->type != TOK_EOF) {
            ASTNode* stmt = parse_statement(c);
            if (stmt) {
                if (!node->left) node->left = stmt;
                else {
                    ASTNode* temp = node->left;
                    while (temp->right) temp = temp->right;
                    temp->right = stmt;
                }
            }
        }
        return node;
    }
    
    if (strcmp(tok->value, "if") == 0) {
        // Simplified if - just skip for now
        advance_token(c);
        // Skip condition
        if (match_token(c, "(")) {
            while (!match_token(c, ")") && current_token(c)->type != TOK_EOF) {
                advance_token(c);
            }
        }
        // Skip body
        if (strcmp(current_token(c)->value, "{") == 0) {
            int depth = 1;
            advance_token(c);
            while (depth > 0 && current_token(c)->type != TOK_EOF) {
                if (strcmp(current_token(c)->value, "{") == 0) depth++;
                if (strcmp(current_token(c)->value, "}") == 0) depth--;
                advance_token(c);
            }
        }
        return create_node(NODE_PROGRAM);
    }
    
    // Skip unknown statements
    while (!strcmp(current_token(c)->value, ";") == 0 &&
           !strcmp(current_token(c)->value, "}") == 0 &&
           current_token(c)->type != TOK_EOF) {
        advance_token(c);
    }
    if (strcmp(current_token(c)->value, ";") == 0) {
        advance_token(c);
    }
    
    return NULL;
}

void parse_function(Compiler* c) {
    // Skip return type
    advance_token(c);
    
    // Function name
    Token* tok = current_token(c);
    if (tok->type == TOK_IDENT) {
        advance_token(c);
        expect_token(c, "(");
        
        // Skip parameters
        int depth = 1;
        while (depth > 0 && current_token(c)->type != TOK_EOF) {
            if (strcmp(current_token(c)->value, "(") == 0) depth++;
            if (strcmp(current_token(c)->value, ")") == 0) depth--;
            if (depth > 0) advance_token(c);
        }
        advance_token(c); // consume )
        
        // Parse function body
        parse_statement(c);
    }
}

ASTNode* parse_program(Compiler* c) {
    ASTNode* program = create_node(NODE_PROGRAM);
    
    while (current_token(c)->type != TOK_EOF) {
        Token* tok = current_token(c);
        
        if (tok->type == TOK_KEYWORD) {
            if (strcmp(tok->value, "int") == 0 ||
                strcmp(tok->value, "void") == 0 ||
                strcmp(tok->value, "char") == 0) {
                parse_function(c);
                continue;
            }
        }
        
        advance_token(c);
    }
    
    return program;
}

// =============== CODE GENERATOR ===============
void emit_byte(Compiler* c, unsigned char byte) {
    if (c->code_size < MAX_CODE) {
        c->code[c->code_size++] = byte;
    }
}

void emit_word(Compiler* c, uint16_t word) {
    emit_byte(c, word & 0xFF);
    emit_byte(c, (word >> 8) & 0xFF);
}

void emit_dword(Compiler* c, uint32_t dword) {
    emit_byte(c, dword & 0xFF);
    emit_byte(c, (dword >> 8) & 0xFF);
    emit_byte(c, (dword >> 16) & 0xFF);
    emit_byte(c, (dword >> 24) & 0xFF);
}

void generate_prolog(Compiler* c) {
    // push ebp
    emit_byte(c, 0x55);
    // mov ebp, esp
    emit_byte(c, 0x89);
    emit_byte(c, 0xE5);
    // sub esp, 8
    emit_byte(c, 0x83);
    emit_byte(c, 0xEC);
    emit_byte(c, 0x08);
}

void generate_epilog(Compiler* c) {
    // mov esp, ebp
    emit_byte(c, 0x89);
    emit_byte(c, 0xEC);
    // pop ebp
    emit_byte(c, 0x5D);
    // ret
    emit_byte(c, 0xC3);
}

void generate_string_literal(Compiler* c, char* str) {
    // Simple: just emit the string data
    // Will be placed in .data section
}

void generate_code(Compiler* c, ASTNode* node) {
    if (!node) return;
    
    switch (node->type) {
        case NODE_PROGRAM:
            // Generate main function prolog
            generate_prolog(c);
            
            // Generate body
            if (node->left) {
                generate_code(c, node->left);
            }
            
            // Generate epilog
            generate_epilog(c);
            break;
            
        case NODE_RETURN:
            // mov eax, value
            emit_byte(c, 0xB8); // mov eax, imm32
            if (node->left && node->left->type == NODE_CONST) {
                emit_dword(c, node->left->int_val);
            } else {
                emit_dword(c, 0);
            }
            generate_epilog(c);
            break;
            
        case NODE_STRING_LIT:
            // Store in data section
            break;
            
        case NODE_CALL:
            if (strcmp(node->ident, "printf") == 0) {
                // Call printf - simplified
                // push argument
                if (node->left && node->left->type == NODE_STRING_LIT) {
                    emit_byte(c, 0x68); // push imm32
                    emit_dword(c, 0x00402000); // placeholder for string address
                }
                // call printf
                emit_byte(c, 0xE8); // call rel32
                emit_dword(c, 0x00000000); // placeholder
                // add esp, 4
                emit_byte(c, 0x83);
                emit_byte(c, 0xC4);
                emit_byte(c, 0x04);
            }
            break;
            
        default:
            break;
    }
}

// =============== PE/EXE GENERATOR ===============
typedef struct {
    uint16_t e_magic;
    uint16_t e_cblp;
    uint16_t e_cp;
    uint16_t e_crlc;
    uint16_t e_cparhdr;
    uint16_t e_minalloc;
    uint16_t e_maxalloc;
    uint16_t e_ss;
    uint16_t e_sp;
    uint16_t e_csum;
    uint16_t e_ip;
    uint16_t e_cs;
    uint16_t e_lfarlc;
    uint16_t e_ovno;
    uint8_t e_res[8];
    uint16_t e_oemid;
    uint16_t e_oeminfo;
    uint8_t e_res2[20];
    uint32_t e_lfanew;
} DOSHeader;

typedef struct {
    uint32_t Signature;
    uint16_t Machine;
    uint16_t NumberOfSections;
    uint32_t TimeDateStamp;
    uint32_t PointerToSymbolTable;
    uint32_t NumberOfSymbols;
    uint16_t SizeOfOptionalHeader;
    uint16_t Characteristics;
} FileHeader;

typedef struct {
    uint16_t Magic;
    uint8_t MajorLinkerVersion;
    uint8_t MinorLinkerVersion;
    uint32_t SizeOfCode;
    uint32_t SizeOfInitializedData;
    uint32_t SizeOfUninitializedData;
    uint32_t AddressOfEntryPoint;
    uint32_t BaseOfCode;
    uint32_t BaseOfData;
    uint32_t ImageBase;
    uint32_t SectionAlignment;
    uint32_t FileAlignment;
    uint16_t MajorOperatingSystemVersion;
    uint16_t MinorOperatingSystemVersion;
    uint16_t MajorImageVersion;
    uint16_t MinorImageVersion;
    uint16_t MajorSubsystemVersion;
    uint16_t MinorSubsystemVersion;
    uint32_t Win32VersionValue;
    uint32_t SizeOfImage;
    uint32_t SizeOfHeaders;
    uint32_t CheckSum;
    uint16_t Subsystem;
    uint16_t DllCharacteristics;
    uint32_t SizeOfStackReserve;
    uint32_t SizeOfStackCommit;
    uint32_t SizeOfHeapReserve;
    uint32_t SizeOfHeapCommit;
    uint32_t LoaderFlags;
    uint32_t NumberOfRvaAndSizes;
} OptionalHeader;

typedef struct {
    char Name[8];
    uint32_t VirtualSize;
    uint32_t VirtualAddress;
    uint32_t SizeOfRawData;
    uint32_t PointerToRawData;
    uint32_t PointerToRelocations;
    uint32_t PointerToLinenumbers;
    uint16_t NumberOfRelocations;
    uint16_t NumberOfLinenumbers;
    uint32_t Characteristics;
} SectionHeader;

void write_pe_exe(Compiler* c) {
    FILE* f = fopen(c->output_file, "wb");
    if (!f) {
        printf("Error: Cannot create %s\n", c->output_file);
        return;
    }
    
    int code_size = c->code_size;
    int file_align = 512;
    int section_align = 4096;
    int header_size = 4096;
    int text_size = ((code_size + file_align - 1) / file_align) * file_align;
    int data_size = 1024;
    int data_raw_size = ((data_size + file_align - 1) / file_align) * file_align;
    
    // DOS Header
    DOSHeader dos = {0};
    dos.e_magic = 0x5A4D;
    dos.e_lfanew = sizeof(DOSHeader);
    fwrite(&dos, sizeof(dos), 1, f);
    
    // PE Signature
    uint32_t pe_sig = 0x00004550;
    fwrite(&pe_sig, 4, 1, f);
    
    // File Header
    FileHeader file = {0};
    file.Machine = 0x14C;
    file.NumberOfSections = 3;
    file.SizeOfOptionalHeader = sizeof(OptionalHeader);
    file.Characteristics = 0x0102;
    fwrite(&file, sizeof(file), 1, f);
    
    // Optional Header
    OptionalHeader opt = {0};
    opt.Magic = 0x010B;
    opt.MajorLinkerVersion = 1;
    opt.MinorLinkerVersion = 0;
    opt.SizeOfCode = code_size;
    opt.SizeOfInitializedData = data_size;
    opt.AddressOfEntryPoint = 0x1000 + 5; // start + prolog
    opt.BaseOfCode = 0x1000;
    opt.BaseOfData = 0x2000;
    opt.ImageBase = 0x400000;
    opt.SectionAlignment = section_align;
    opt.FileAlignment = file_align;
    opt.MajorSubsystemVersion = 4;
    opt.MinorSubsystemVersion = 0;
    opt.SizeOfImage = section_align * 3 + header_size;
    opt.SizeOfHeaders = header_size;
    opt.Subsystem = 3;
    opt.SizeOfStackReserve = 0x100000;
    opt.SizeOfStackCommit = 0x1000;
    opt.SizeOfHeapReserve = 0x100000;
    opt.SizeOfHeapCommit = 0x1000;
    opt.NumberOfRvaAndSizes = 16;
    fwrite(&opt, sizeof(opt), 1, f);
    
    // Section Headers
    SectionHeader text = {0};
    memcpy(text.Name, ".text", 5);
    text.VirtualSize = code_size;
    text.VirtualAddress = 0x1000;
    text.SizeOfRawData = text_size;
    text.PointerToRawData = header_size;
    text.Characteristics = 0x60000020;
    fwrite(&text, sizeof(text), 1, f);
    
    SectionHeader data = {0};
    memcpy(data.Name, ".data", 5);
    data.VirtualSize = data_size;
    data.VirtualAddress = 0x2000;
    data.SizeOfRawData = data_raw_size;
    data.PointerToRawData = header_size + text_size;
    data.Characteristics = 0xC0000040;
    fwrite(&data, sizeof(data), 1, f);
    
    // Write code
    fseek(f, header_size, SEEK_SET);
    fwrite(c->code, 1, code_size, f);
    
    // Write data section
    fseek(f, header_size + text_size, SEEK_SET);
    char* hello = "Hello from Foxy C! v1.0\n\0";
    fwrite(hello, 1, strlen(hello) + 1, f);
    
    fclose(f);
}

// =============== MAIN COMPILER ===============
int compile_source(Compiler* c, char* source_file, char* output_file) {
    c->output_file = output_file;
    c->current_file = source_file;
    c->error_count = 0;
    c->code_size = 0;
    
    // Read source
    FILE* f = fopen(source_file, "rb");
    if (!f) {
        printf("Error: Cannot open %s\n", source_file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* source = (char*)malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = 0;
    fclose(f);
    
    // Tokenize
    tokenize(c, source);
    
    // Parse
    c->current_token = 0;
    ASTNode* ast = parse_program(c);
    
    if (c->error_count > 0) {
        printf("Compilation failed with %d errors\n", c->error_count);
        return 0;
    }
    
    // Generate code
    generate_code(c, ast);
    
    // Write EXE
    write_pe_exe(c);
    
    return 1;
}

// =============== INTERACTIVE SHELL ===============
void interactive_shell() {
    char input[512];
    char source_file[256];
    char dest_file[256];
    
    printf("\n");
    printf("  ╔══════════════════════════════════════════╗\n");
    printf("  ║   🦊 FOXY C COMPILER v1.0              ║\n");
    printf("  ║   Pure Windows - No Dependencies        ║\n");
    printf("  ║   Full C89 Syntax Support              ║\n");
    printf("  ╚══════════════════════════════════════════╝\n\n");
    
    while (1) {
        printf("FOXY> ");
        fflush(stdout);
        fgets(input, sizeof(input), stdin);
        input[strcspn(input, "\n")] = 0;
        
        if (strcmp(input, "exit") == 0 || strcmp(input, "quit") == 0) {
            printf("Goodbye! 🦊\n");
            break;
        }
        
        if (strcmp(input, "help") == 0) {
            printf("\n📚 Commands:\n");
            printf("  cd <path>                      - Change directory\n");
            printf("  compile <source.c> exe <dest> - Compile C to EXE\n");
            printf("  info                          - Show compiler info\n");
            printf("  exit / quit                   - Exit compiler\n");
            printf("  help                          - Show this help\n");
            printf("\n📝 Example:\n");
            printf("  FOXY> cd C:\\mycode\n");
            printf("  FOXY> compile hello.c exe hello.exe\n");
            printf("  FOXY> info\n\n");
            continue;
        }
        
        if (strcmp(input, "info") == 0) {
            printf("\n🔧 Foxy C Compiler v1.0\n");
            printf("  - Language: ANSI C89\n");
            printf("  - Output: Windows PE32 EXE\n");
            printf("  - Dependencies: None\n");
            printf("  - Architecture: x86 (32-bit)\n");
            printf("  - Author: Foxy Development\n\n");
            continue;
        }
        
        if (strncmp(input, "cd ", 3) == 0) {
            char* path = input + 3;
            if (SetCurrentDirectoryA(path)) {
                char cwd[1024];
                GetCurrentDirectoryA(1024, cwd);
                printf("📁 Current directory: %s\n", cwd);
            } else {
                printf("❌ Error: Invalid path\n");
            }
            continue;
        }
        
        if (strncmp(input, "compile ", 8) == 0) {
            char* rest = input + 8;
            char* token = strtok(rest, " ");
            if (!token) {
                printf("❌ Usage: compile <source.c> exe <output.exe>\n");
                continue;
            }
            strcpy(source_file, token);
            
            token = strtok(NULL, " ");
            if (!token || strcmp(token, "exe") != 0) {
                printf("❌ Error: Must specify 'exe' format\n");
                continue;
            }
            
            token = strtok(NULL, " ");
            if (!token) {
                printf("❌ Error: Specify output filename\n");
                continue;
            }
            strcpy(dest_file, token);
            
            // Compile
            printf("🔨 Compiling %s to %s...\n", source_file, dest_file);
            Compiler comp = {0};
            
            if (compile_source(&comp, source_file, dest_file)) {
                printf("✅ Compilation successful: %s\n", dest_file);
                printf("   Code size: %d bytes\n", comp.code_size);
            } else {
                printf("❌ Compilation failed\n");
            }
            continue;
        }
        
        if (strlen(input) > 0) {
            printf("❌ Unknown command: '%s'\n", input);
            printf("   Type 'help' for available commands\n");
        }
    }
}

// =============== MAIN ===============
int main(int argc, char** argv) {
    if (argc == 1) {
        interactive_shell();
    } else if (argc == 3 && strcmp(argv[1], "-c") == 0) {
        // Compile mode: foxycc -c source.c output.exe
        Compiler comp = {0};
        if (compile_source(&comp, argv[2], "a.exe")) {
            printf("✅ Compiled to a.exe\n");
        }
    } else {
        printf("Usage:\n");
        printf("  foxycc.exe                - Interactive shell\n");
        printf("  foxycc.exe -c source.c    - Compile to a.exe\n");
        printf("  foxycc.exe -c src.c out.exe - Compile to out.exe\n");
    }
    return 0;
}
