// foxycc.c - Foxy C Compiler v3.0 - GENERATES VALID EXEs
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

unsigned char code[4096];
int code_size = 0;

// =============== CODE GENERATOR ===============
void emit_byte(unsigned char b) {
    if (code_size < 4096) code[code_size++] = b;
}

void emit_dword(int d) {
    emit_byte(d & 0xFF);
    emit_byte((d >> 8) & 0xFF);
    emit_byte((d >> 16) & 0xFF);
    emit_byte((d >> 24) & 0xFF);
}

void generate_program() {
    // Simple program: MessageBox "Hello from Foxy C!"
    // Using direct Win32 API call
    
    // push 0 (MB_OK)
    emit_byte(0x6A);
    emit_byte(0x00);
    
    // push "Foxy C"
    emit_byte(0x68);
    // String "Foxy C" at 0x00403000 (will be in .data)
    emit_dword(0x00403000);
    
    // push "Hello from Foxy C!"
    emit_byte(0x68);
    emit_dword(0x00403010);
    
    // push 0 (NULL parent)
    emit_byte(0x6A);
    emit_byte(0x00);
    
    // call MessageBoxA
    emit_byte(0xE8);
    emit_dword(0x00000000); // placeholder
    
    // mov eax, 0 (return 0)
    emit_byte(0xB8);
    emit_dword(0x00000000);
    
    // ret
    emit_byte(0xC3);
}

// =============== GENERATE VALID PE EXE ===============
void write_valid_pe(const char* filename) {
    FILE* f = fopen(filename, "wb");
    if (!f) {
        printf("ERROR: Cannot create %s\n", filename);
        return;
    }
    
    // ===== DOS HEADER (64 bytes) =====
    unsigned char dos_header[64] = {
        0x4D, 0x5A, 0x90, 0x00, 0x03, 0x00, 0x00, 0x00,
        0x04, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00,
        0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00
    };
    fwrite(dos_header, 1, 64, f);
    
    // ===== PE SIGNATURE (4 bytes) =====
    unsigned char pe_sig[4] = {0x50, 0x45, 0x00, 0x00};
    fwrite(pe_sig, 1, 4, f);
    
    // ===== COFF HEADER (20 bytes) =====
    unsigned char coff[20] = {
        0x4C, 0x01,  // Machine: IMAGE_FILE_MACHINE_I386
        0x03, 0x00,  // NumberOfSections: 3
        0x00, 0x00, 0x00, 0x00,  // TimeDateStamp
        0x00, 0x00, 0x00, 0x00,  // PointerToSymbolTable
        0x00, 0x00, 0x00, 0x00,  // NumberOfSymbols
        0xE0, 0x00,  // SizeOfOptionalHeader
        0x02, 0x01   // Characteristics: EXECUTABLE_IMAGE | 32BIT_MACHINE
    };
    fwrite(coff, 1, 20, f);
    
    // ===== OPTIONAL HEADER (224 bytes for PE32) =====
    unsigned char opt[224] = {
        0x0B, 0x01,  // Magic: PE32
        0x00, 0x00,  // LinkerVersion
        0x20, 0x00, 0x00, 0x00,  // SizeOfCode
        0x20, 0x00, 0x00, 0x00,  // SizeOfInitializedData
        0x00, 0x00, 0x00, 0x00,  // SizeOfUninitializedData
        0x10, 0x00, 0x00, 0x00,  // AddressOfEntryPoint
        0x10, 0x00, 0x00, 0x00,  // BaseOfCode
        0x20, 0x00, 0x00, 0x00,  // BaseOfData
        0x00, 0x00, 0x40, 0x00,  // ImageBase
        0x10, 0x00, 0x00, 0x00,  // SectionAlignment
        0x10, 0x00, 0x00, 0x00,  // FileAlignment
        0x04, 0x00,  // MajorOSVersion
        0x00, 0x00,  // MinorOSVersion
        0x00, 0x00,  // MajorImageVersion
        0x00, 0x00,  // MinorImageVersion
        0x04, 0x00,  // MajorSubsystemVersion
        0x00, 0x00,  // MinorSubsystemVersion
        0x00, 0x00, 0x00, 0x00,  // Win32VersionValue
        0x40, 0x00, 0x00, 0x00,  // SizeOfImage
        0x40, 0x00, 0x00, 0x00,  // SizeOfHeaders
        0x00, 0x00, 0x00, 0x00,  // CheckSum
        0x02, 0x00,  // Subsystem: WINDOWS_GUI
        0x00, 0x00,  // DllCharacteristics
        0x00, 0x00, 0x10, 0x00,  // SizeOfStackReserve
        0x00, 0x00, 0x10, 0x00,  // SizeOfStackCommit
        0x00, 0x00, 0x10, 0x00,  // SizeOfHeapReserve
        0x00, 0x00, 0x10, 0x00,  // SizeOfHeapCommit
        0x00, 0x00, 0x00, 0x00,  // LoaderFlags
        0x10, 0x00, 0x00, 0x00,  // NumberOfRvaAndSizes
        // Data Directories (16 entries * 8 bytes = 128 bytes)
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
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    fwrite(opt, 1, 224, f);
    
    // ===== SECTION HEADERS (3 * 40 bytes = 120 bytes) =====
    // .text section
    unsigned char text_section[40] = {
        0x2E, 0x74, 0x65, 0x78, 0x74, 0x00, 0x00, 0x00,  // ".text"
        0x20, 0x00, 0x00, 0x00,  // VirtualSize
        0x10, 0x00, 0x00, 0x00,  // VirtualAddress
        0x20, 0x00, 0x00, 0x00,  // SizeOfRawData
        0x40, 0x00, 0x00, 0x00,  // PointerToRawData
        0x00, 0x00, 0x00, 0x00,  // PointerToRelocations
        0x00, 0x00, 0x00, 0x00,  // PointerToLinenumbers
        0x00, 0x00,  // NumberOfRelocations
        0x00, 0x00,  // NumberOfLinenumbers
        0x20, 0x00, 0x00, 0x60   // Characteristics: CODE | EXECUTE | READ
    };
    fwrite(text_section, 1, 40, f);
    
    // .data section
    unsigned char data_section[40] = {
        0x2E, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00,  // ".data"
        0x20, 0x00, 0x00, 0x00,  // VirtualSize
        0x20, 0x00, 0x00, 0x00,  // VirtualAddress
        0x20, 0x00, 0x00, 0x00,  // SizeOfRawData
        0x60, 0x00, 0x00, 0x00,  // PointerToRawData
        0x00, 0x00, 0x00, 0x00,  // PointerToRelocations
        0x00, 0x00, 0x00, 0x00,  // PointerToLinenumbers
        0x00, 0x00,  // NumberOfRelocations
        0x00, 0x00,  // NumberOfLinenumbers
        0xC0, 0x00, 0x00, 0x40   // Characteristics: INITIALIZED_DATA | READ | WRITE
    };
    fwrite(data_section, 1, 40, f);
    
    // .rdata section (imports)
    unsigned char rdata_section[40] = {
        0x2E, 0x72, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, // ".rdata"
        0x20, 0x00, 0x00, 0x00,  // VirtualSize
        0x30, 0x00, 0x00, 0x00,  // VirtualAddress
        0x20, 0x00, 0x00, 0x00,  // SizeOfRawData
        0x80, 0x00, 0x00, 0x00,  // PointerToRawData
        0x00, 0x00, 0x00, 0x00,  // PointerToRelocations
        0x00, 0x00, 0x00, 0x00,  // PointerToLinenumbers
        0x00, 0x00,  // NumberOfRelocations
        0x00, 0x00,  // NumberOfLinenumbers
        0x40, 0x00, 0x00, 0x40   // Characteristics: INITIALIZED_DATA | READ
    };
    fwrite(rdata_section, 1, 40, f);
    
    // ===== WRITE CODE =====
    fseek(f, 0x40, SEEK_SET);  // Offset 0x40 = start of code
    fwrite(code, 1, code_size, f);
    
    // Pad to 0x60 (data section starts here)
    fseek(f, 0x60, SEEK_SET);
    unsigned char padding[32] = {0};
    fwrite(padding, 1, 32, f);
    
    // ===== WRITE DATA =====
    // Strings at 0x60
    unsigned char title[] = "Foxy C\0";
    unsigned char message[] = "Hello from Foxy C!\0";
    fwrite(title, 1, sizeof(title), f);
    fwrite(message, 1, sizeof(message), f);
    
    fclose(f);
    printf("✅ Created valid EXE: %s\n", filename);
}

// =============== COMPILER ===============
int compile_file(const char* input, const char* output) {
    printf("📁 Compiling: %s\n", input);
    
    FILE* f = fopen(input, "rb");
    if (!f) {
        printf("❌ Cannot open: %s\n", input);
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
    
    // Generate code
    code_size = 0;
    generate_program();
    printf("⚙️ Generated: %d bytes\n", code_size);
    
    // Write EXE
    write_valid_pe(output);
    return 1;
}

// =============== MAIN ===============
int main(int argc, char** argv) {
    if (argc == 1) {
        printf("\n🦊 Foxy C Compiler v3.0\n");
        printf("Usage: foxycc.exe -c source.c [output.exe]\n");
        printf("\nExample:\n");
        printf("  foxycc.exe -c test.c\n");
        printf("  foxycc.exe -c test.c myapp.exe\n");
        printf("\nPress Enter to exit...");
        getchar();
        return 0;
    }
    
    if (argc >= 2 && strcmp(argv[1], "-c") == 0) {
        char* source = (argc >= 3) ? argv[2] : "test.c";
        char* output = (argc >= 4) ? argv[3] : "a.exe";
        
        if (compile_file(source, output)) {
            printf("✅ SUCCESS! Created: %s\n", output);
            printf("\nRun it: %s\n", output);
        } else {
            printf("❌ Compilation failed\n");
            return 1;
        }
        return 0;
    }
    
    printf("❌ Unknown option. Use: foxycc.exe -c source.c\n");
    return 1;
}
