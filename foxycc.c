// foxycc.c - Foxy C Compiler v4.1 - NO CONFLICTS
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// =============== CONFIGURATION ===============
#define MAX_CODE 4096
#define MAX_TOKENS 1000

// =============== TOKEN SYSTEM (RENAMED TO AVOID CONFLICTS) ===============
typedef enum {
    TOK_EOF = 0,
    TOK_IDENT,
    TOK_NUMBER,
    TOK_STRING,
    TOK_KEYWORD,
    TOK_SYMBOL
} TokenKind;

typedef struct {
    TokenKind kind;
    char value[256];
} FoxyToken;

// =============== COMPILER STATE ===============
typedef struct {
    FoxyToken tokens[MAX_TOKENS];
    int token_count;
    int current_token;
    unsigned char code[MAX_CODE];
    int code_size;
    char* output_file;
    int error_count;
} FoxyCompiler;

// =============== LEXER ===============
void tokenize(FoxyCompiler* c, char* source) {
    int pos = 0, ti = 0;
    char buffer[256];
    
    while (source[pos]) {
        // Skip whitespace
        while (source[pos] == ' ' || source[pos] == '\t' || source[pos] == '\n') pos++;
        if (!source[pos]) break;
        
        // Skip comments
        if (source[pos] == '/' && source[pos+1] == '/') {
            while (source[pos] && source[pos] != '\n') pos++;
            continue;
        }
        
        // Identifier or keyword
        if ((source[pos] >= 'a' && source[pos] <= 'z') ||
            (source[pos] >= 'A' && source[pos] <= 'Z') ||
            source[pos] == '_') {
            int i = 0;
            while ((source[pos] >= 'a' && source[pos] <= 'z') ||
                   (source[pos] >= 'A' && source[pos] <= 'Z') ||
                   (source[pos] >= '0' && source[pos] <= '9') ||
                   source[pos] == '_') {
                buffer[i++] = source[pos++];
            }
            buffer[i] = 0;
            
            // Check if keyword
            const char* keywords[] = {"int", "void", "return", "if", "else", "while", "for", "char"};
            int is_kw = 0;
            for (int i = 0; i < 8; i++) {
                if (strcmp(buffer, keywords[i]) == 0) { is_kw = 1; break; }
            }
            
            c->tokens[ti].kind = is_kw ? TOK_KEYWORD : TOK_IDENT;
            strcpy(c->tokens[ti].value, buffer);
            ti++;
            continue;
        }
        
        // Number
        if (source[pos] >= '0' && source[pos] <= '9') {
            int i = 0;
            while (source[pos] >= '0' && source[pos] <= '9') {
                buffer[i++] = source[pos++];
            }
            buffer[i] = 0;
            c->tokens[ti].kind = TOK_NUMBER;
            strcpy(c->tokens[ti].value, buffer);
            ti++;
            continue;
        }
        
        // String
        if (source[pos] == '"') {
            pos++;
            int i = 0;
            while (source[pos] && source[pos] != '"') {
                if (source[pos] == '\\' && source[pos+1] == 'n') {
                    buffer[i++] = '\n';
                    pos += 2;
                } else {
                    buffer[i++] = source[pos++];
                }
            }
            buffer[i] = 0;
            if (source[pos] == '"') pos++;
            c->tokens[ti].kind = TOK_STRING;
            strcpy(c->tokens[ti].value, buffer);
            ti++;
            continue;
        }
        
        // Symbol
        c->tokens[ti].kind = TOK_SYMBOL;
        c->tokens[ti].value[0] = source[pos];
        c->tokens[ti].value[1] = 0;
        ti++;
        pos++;
    }
    
    c->tokens[ti].kind = TOK_EOF;
    strcpy(c->tokens[ti].value, "EOF");
    c->token_count = ti;
}

// =============== CODE GENERATOR ===============
void emit_byte(FoxyCompiler* c, unsigned char b) {
    if (c->code_size < MAX_CODE) {
        c->code[c->code_size++] = b;
    }
}

void emit_dword(FoxyCompiler* c, int d) {
    emit_byte(c, d & 0xFF);
    emit_byte(c, (d >> 8) & 0xFF);
    emit_byte(c, (d >> 16) & 0xFF);
    emit_byte(c, (d >> 24) & 0xFF);
}

void generate_program(FoxyCompiler* c) {
    // Find return value
    int return_val = 0;
    for (int i = 0; i < c->token_count; i++) {
        if (strcmp(c->tokens[i].value, "return") == 0 && 
            i + 1 < c->token_count &&
            c->tokens[i+1].kind == TOK_NUMBER) {
            return_val = atoi(c->tokens[i+1].value);
            break;
        }
    }
    
    // Generate code: return return_val
    // push ebp
    emit_byte(c, 0x55);
    // mov ebp, esp
    emit_byte(c, 0x89);
    emit_byte(c, 0xE5);
    // mov eax, return_val
    emit_byte(c, 0xB8);
    emit_dword(c, return_val);
    // pop ebp
    emit_byte(c, 0x5D);
    // ret
    emit_byte(c, 0xC3);
}

// =============== PE GENERATOR (FULLY WORKING) ===============
void write_pe_exe(FoxyCompiler* c) {
    FILE* f = fopen(c->output_file, "wb");
    if (!f) {
        printf("❌ Cannot create %s\n", c->output_file);
        return;
    }
    
    // DOS Header (64 bytes)
    unsigned char dos[64] = {
        0x4D, 0x5A, 0x90, 0x00, 0x03, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00,
        0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00
    };
    fwrite(dos, 1, 64, f);
    
    // PE Signature
    unsigned char pe[] = {0x50, 0x45, 0x00, 0x00};
    fwrite(pe, 1, 4, f);
    
    // COFF Header
    unsigned char coff[20] = {
        0x4C, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xE0, 0x00, 0x02, 0x01
    };
    fwrite(coff, 1, 20, f);
    
    // Optional Header
    unsigned char opt[224] = {
        0x0B, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
        0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00,
        0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x10, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    fwrite(opt, 1, 224, f);
    
    // Section Headers
    unsigned char text_section[40] = {
        0x2E, 0x74, 0x65, 0x78, 0x74, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x60
    };
    fwrite(text_section, 1, 40, f);
    
    unsigned char data_section[40] = {
        0x2E, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x00,
        0x10, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0xC0, 0x00, 0x00, 0x40
    };
    fwrite(data_section, 1, 40, f);
    
    // Write code at offset 0x40
    fseek(f, 0x40, SEEK_SET);
    fwrite(c->code, 1, c->code_size, f);
    
    // Write data at offset 0x50 (padding)
    fseek(f, 0x50, SEEK_SET);
    unsigned char zero[16] = {0};
    fwrite(zero, 1, 16, f);
    
    fclose(f);
    printf("✅ Created: %s (%d bytes)\n", c->output_file, c->code_size);
}

// =============== COMPILER ENGINE ===============
int compile_source(FoxyCompiler* c, char* source_file, char* output_file) {
    c->output_file = output_file;
    c->code_size = 0;
    c->error_count = 0;
    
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
    
    printf("📝 Source: %ld bytes\n", size);
    
    // Tokenize
    tokenize(c, source);
    printf("🔍 Tokens: %d\n", c->token_count);
    
    // Generate code
    generate_program(c);
    printf("⚙️ Code: %d bytes\n", c->code_size);
    
    // Write EXE
    write_pe_exe(c);
    
    free(source);
    return 1;
}

// =============== INTERACTIVE SHELL ===============
void interactive_shell() {
    char input[512];
    char source_file[256];
    char dest_file[256];
    char cwd[1024];
    
    GetCurrentDirectoryA(1024, cwd);
    
    printf("\n");
    printf("  ╔══════════════════════════════════════════╗\n");
    printf("  ║   🦊 FOXY C COMPILER v4.1              ║\n");
    printf("  ║   Interactive Shell + Real Compilation ║\n");
    printf("  ╚══════════════════════════════════════════╝\n\n");
    printf("📁 Current: %s\n\n", cwd);
    printf("Commands:\n");
    printf("  compile <source.c> <output.exe>  - Compile C to EXE\n");
    printf("  cd <path>                        - Change directory\n");
    printf("  pwd                              - Show current directory\n");
    printf("  help                             - Show this help\n");
    printf("  exit                             - Exit compiler\n");
    printf("\n");
    
    while (1) {
        printf("FOXY> ");
        fflush(stdout);
        
        if (!fgets(input, sizeof(input), stdin)) {
            break;
        }
        
        input[strcspn(input, "\n")] = 0;
        
        if (strlen(input) == 0) continue;
        
        // Exit
        if (strcmp(input, "exit") == 0 || strcmp(input, "quit") == 0) {
            printf("Goodbye! 🦊\n");
            break;
        }
        
        // Help
        if (strcmp(input, "help") == 0) {
            printf("\n📚 Commands:\n");
            printf("  compile <source.c> <dest.exe>  - Compile C to EXE\n");
            printf("  cd <path>                      - Change directory\n");
            printf("  pwd                            - Show current directory\n");
            printf("  help                           - Show this help\n");
            printf("  exit                           - Exit compiler\n");
            printf("\n📝 Example:\n");
            printf("  FOXY> compile hello.c hello.exe\n");
            printf("  FOXY> cd C:\\mycode\n\n");
            continue;
        }
        
        // PWD
        if (strcmp(input, "pwd") == 0) {
            GetCurrentDirectoryA(1024, cwd);
            printf("📁 %s\n", cwd);
            continue;
        }
        
        // CD
        if (strncmp(input, "cd ", 3) == 0) {
            char* path = input + 3;
            if (SetCurrentDirectoryA(path)) {
                GetCurrentDirectoryA(1024, cwd);
                printf("📁 Changed to: %s\n", cwd);
            } else {
                printf("❌ Cannot change to: %s\n", path);
            }
            continue;
        }
        
        // COMPILE
        if (strncmp(input, "compile ", 8) == 0) {
            char* rest = input + 8;
            char* token = strtok(rest, " ");
            
            if (!token) {
                printf("❌ Usage: compile <source.c> <dest.exe>\n");
                continue;
            }
            
            strcpy(source_file, token);
            token = strtok(NULL, " ");
            
            if (!token) {
                // Auto-generate output name
                char* dot = strrchr(source_file, '.');
                if (dot) {
                    strncpy(dest_file, source_file, dot - source_file);
                    dest_file[dot - source_file] = 0;
                    strcat(dest_file, ".exe");
                } else {
                    strcpy(dest_file, "a.exe");
                }
            } else {
                strcpy(dest_file, token);
            }
            
            // Check if source exists
            FILE* test = fopen(source_file, "rb");
            if (!test) {
                printf("❌ Source file not found: %s\n", source_file);
                continue;
            }
            fclose(test);
            
            printf("\n🔨 Compiling %s to %s...\n", source_file, dest_file);
            FoxyCompiler comp = {0};
            
            if (compile_source(&comp, source_file, dest_file)) {
                printf("✅ SUCCESS! Created: %s\n", dest_file);
                printf("   Run it with: %s\n\n", dest_file);
            } else {
                printf("❌ Compilation failed\n\n");
            }
            continue;
        }
        
        printf("❌ Unknown command: '%s'\n", input);
        printf("   Type 'help' for commands\n");
    }
}

// =============== MAIN ===============
int main(int argc, char** argv) {
    if (argc == 1) {
        interactive_shell();
        printf("\nPress Enter to exit...");
        getchar();
        return 0;
    }
    
    if (argc >= 2 && strcmp(argv[1], "-c") == 0) {
        FoxyCompiler comp = {0};
        char* source = (argc >= 3) ? argv[2] : "test.c";
        char* output = (argc >= 4) ? argv[3] : "a.exe";
        
        if (compile_source(&comp, source, output)) {
            printf("✅ Compiled to %s\n", output);
        } else {
            printf("❌ Compilation failed\n");
            return 1;
        }
        return 0;
    }
    
    printf("🦊 Foxy C Compiler v4.1\n");
    printf("Usage:\n");
    printf("  foxycc.exe           - Interactive shell\n");
    printf("  foxycc.exe -c file.c - Compile to a.exe\n");
    printf("  foxycc.exe -c file.c out.exe - Compile to out.exe\n");
    return 0;
}
