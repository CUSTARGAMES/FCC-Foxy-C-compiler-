// foxycc_debug.c - Debug version with error messages
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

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
} TokenTypeEnum;

typedef struct {
    TokenTypeEnum type;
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
} NodeTypeEnum;

typedef struct ASTNode {
    NodeTypeEnum type;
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
    int debug;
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
    lexer_next(l);
    while (l->current != '"' && l->current != 0) {
        if (l->current == '\\') {
            lexer_next(l);
            switch(l->current) {
                case 'n': buffer[i++] = '\n'; break;
                case 't': buffer[i++] = '\t'; break;
                case 'r': buffer[i++] = '\r'; break;
                default: buffer[i++] = l->current;
            }
        } else {
            buffer[i++] = l->current;
        }
        lexer_next(l);
    }
    buffer[i] = 0;
    lexer_next(l);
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
        
        if (l.current >= '0' && l.current <= '9') {
            lexer_read_number(&l, buffer);
            c->tokens[ti].type = TOK_NUMBER;
            strcpy(c->tokens[ti].value, buffer);
            c->tokens[ti].line = l.line;
            c->tokens[ti].col = l.col;
            ti++;
            continue;
        }
        
        if (l.current == '"') {
            lexer_read_string(&l, buffer);
            c->tokens[ti].type = TOK_STRING;
            strcpy(c->tokens[ti].value, buffer);
            c->tokens[ti].line = l.line;
            c->tokens[ti].col = l.col;
            ti++;
            continue;
        }
        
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
    
    if (c->debug) {
        printf("Token count: %d\n", ti);
        for (int i = 0; i < ti; i++) {
            printf("  Token %d: %s\n", i, c->tokens[i].value);
        }
    }
}

// =============== SIMPLE PARSER ===============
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

ASTNode* create_node(NodeTypeEnum type) {
    ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
    memset(node, 0, sizeof(ASTNode));
    node->type = type;
    return node;
}

ASTNode* parse_expression(Compiler* c) {
    Token* tok = current_token(c);
    
    if (tok->type == TOK_NUMBER) {
        ASTNode* node = create_node(NODE_CONST);
        node->int_val = atoi(tok->value);
        advance_token(c);
        return node;
    }
    
    if (tok->type == TOK_STRING) {
        ASTNode* node = create_node(NODE_STRING_LIT);
        node->str_val = _strdup(tok->value);
        advance_token(c);
        return node;
    }
    
    if (tok->type == TOK_IDENT) {
        ASTNode* node = create_node(NODE_CALL);
        strcpy(node->ident, tok->value);
        advance_token(c);
        if (match_token(c, "(")) {
            while (!match_token(c, ")") && current_token(c)->type != TOK_EOF) {
                if (current_token(c)->type != TOK_EOF) advance_token(c);
            }
        }
        return node;
    }
    
    if (match_token(c, "(")) {
        ASTNode* node = parse_expression(c);
        match_token(c, ")");
        return node;
    }
    
    return NULL;
}

ASTNode* parse_statement(Compiler* c) {
    Token* tok = current_token(c);
    
    if (strcmp(tok->value, "return") == 0) {
        ASTNode* node = create_node(NODE_RETURN);
        advance_token(c);
        node->left = parse_expression(c);
        match_token(c, ";");
        return node;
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
    
    // Skip unknown statements
    while (!match_token(c, ";") && current_token(c)->type != TOK_EOF) {
        if (strcmp(current_token(c)->value, "}") == 0) break;
        advance_token(c);
    }
    return NULL;
}

void parse_function(Compiler* c) {
    advance_token(c); // skip return type
    Token* tok = current_token(c);
    if (tok->type == TOK_IDENT) {
        advance_token(c);
        match_token(c, "(");
        int depth = 1;
        while (depth > 0 && current_token(c)->type != TOK_EOF) {
            if (strcmp(current_token(c)->value, "(") == 0) depth++;
            if (strcmp(current_token(c)->value, ")") == 0) depth--;
            if (depth > 0) advance_token(c);
        }
        advance_token(c);
        parse_statement(c);
    }
}

void parse_program(Compiler* c) {
    while (current_token(c)->type != TOK_EOF) {
        Token* tok = current_token(c);
        if (tok->type == TOK_KEYWORD) {
            if (strcmp(tok->value, "int") == 0 || strcmp(tok->value, "void") == 0) {
                parse_function(c);
                continue;
            }
        }
        advance_token(c);
    }
}

// =============== CODE GENERATOR ===============
void emit_byte(Compiler* c, unsigned char byte) {
    if (c->code_size < MAX_CODE) {
        c->code[c->code_size++] = byte;
    }
}

void emit_dword(Compiler* c, uint32_t dword) {
    emit_byte(c, dword & 0xFF);
    emit_byte(c, (dword >> 8) & 0xFF);
    emit_byte(c, (dword >> 16) & 0xFF);
    emit_byte(c, (dword >> 24) & 0xFF);
}

void generate_code(Compiler* c) {
    // Simple program: just return 42
    // push ebp
    emit_byte(c, 0x55);
    // mov ebp, esp
    emit_byte(c, 0x89);
    emit_byte(c, 0xE5);
    // mov eax, 42
    emit_byte(c, 0xB8);
    emit_dword(c, 42);
    // pop ebp
    emit_byte(c, 0x5D);
    // ret
    emit_byte(c, 0xC3);
}

// =============== SIMPLE PE GENERATOR ===============
void write_simple_pe(Compiler* c) {
    FILE* f = fopen(c->output_file, "wb");
    if (!f) {
        printf("ERROR: Cannot create %s\n", c->output_file);
        return;
    }
    
    // DOS Header
    unsigned char dos_header[] = {
        0x4D, 0x5A, 0x90, 0x00, 0x03, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00,
        0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00
    };
    fwrite(dos_header, 1, sizeof(dos_header), f);
    
    // PE Signature
    unsigned char pe_sig[] = {0x50, 0x45, 0x00, 0x00};
    fwrite(pe_sig, 1, 4, f);
    
    // COFF Header
    unsigned char coff_header[] = {
        0x4C, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE0, 0x00, 0x02, 0x01
    };
    fwrite(coff_header, 1, sizeof(coff_header), f);
    
    // Optional Header (simplified)
    unsigned char opt_header[] = {
        0x0B, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00,
        0x10, 0x00, 0x00, 0x10, 0x00, 0x00, 0x02, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x10, 0x00, 0x00, 0x10, 0x00, 0x00,
        0x00, 0x00, 0x10, 0x00, 0x00, 0x10, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    fwrite(opt_header, 1, sizeof(opt_header), f);
    
    // Section Header .text
    unsigned char text_section[] = {
        0x2E, 0x74, 0x65, 0x78, 0x74, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x60
    };
    fwrite(text_section, 1, sizeof(text_section), f);
    
    // Write code
    int padding = 0x400 - c->code_size;
    fwrite(c->code, 1, c->code_size, f);
    for (int i = 0; i < padding; i++) {
        fputc(0x00, f);
    }
    
    fclose(f);
    
    if (c->debug) {
        printf("✅ Wrote PE file: %s (%d bytes code)\n", c->output_file, c->code_size);
    }
}

// =============== COMPILER ===============
int compile_source(Compiler* c, char* source_file, char* output_file) {
    c->output_file = output_file;
    c->error_count = 0;
    c->code_size = 0;
    
    printf("📁 Reading: %s\n", source_file);
    
    // Read source
    FILE* f = fopen(source_file, "rb");
    if (!f) {
        printf("❌ Cannot open: %s\n", source_file);
        return 0;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* source = (char*)malloc(size + 1);
    fread(source, 1, size, f);
    source[size] = 0;
    fclose(f);
    
    printf("📝 Source size: %ld bytes\n", size);
    
    // Tokenize
    tokenize(c, source);
    printf("🔍 Token count: %d\n", c->token_count);
    
    // Parse
    c->current_token = 0;
    parse_program(c);
    
    // Generate code
    generate_code(c);
    printf("⚙️ Code size: %d bytes\n", c->code_size);
    
    // Write EXE
    write_simple_pe(c);
    
    return 1;
}

// =============== MAIN ===============
int main(int argc, char** argv) {
    printf("🦊 Foxy C Compiler v1.0 (Debug)\n\n");
    
    if (argc >= 2 && strcmp(argv[1], "-c") == 0) {
        Compiler comp = {0};
        comp.debug = 1;
        char* source = (argc >= 3) ? argv[2] : "test.c";
        char* output = (argc >= 4) ? argv[3] : "a.exe";
        
        printf("🎯 Compile: %s -> %s\n", source, output);
        
        if (compile_source(&comp, source, output)) {
            printf("✅ SUCCESS! Created: %s\n", output);
            return 0;
        } else {
            printf("❌ FAILED!\n");
            return 1;
        }
    }
    
    printf("Usage: foxycc.exe -c source.c [output.exe]\n");
    return 0;
}
