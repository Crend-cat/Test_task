#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <windows.h>
#include <wincrypt.h>
#include <WinCryptEx.h>

typedef struct res {
    char name[MAX_PATH];
    BYTE hash[32];
}res;


void PrintWinApiError(const char* context, const DWORD err) {
    fprintf(stderr, "Error with %s\n Code: %u\n\n", context, (unsigned)err);
}

int FreeFile(FILE** File, HCRYPTHASH* hHash) {
    int result = 0;
    if (File != NULL && *File != NULL) {
        FILE* temp = *File;
        *File = NULL;
        if (fclose(temp) == EOF) {
            int error = errno;
            fprintf(stderr, "fclose failed: %s\n", strerror(error));
            result = 1;
        }
    }

    if (hHash != NULL && *hHash != 0) {
        if (CryptDestroyHash(*hHash)) {
            *hHash = 0;
        }
        else {
            DWORD error = GetLastError();
            PrintWinApiError("CryptDestroyHash", error);
            result = 1;
        }
    }

    return result;
}

int FreeAll(HANDLE* hFind, HCRYPTPROV* hCryptProv, res** Data, FILE** File, HCRYPTHASH* hHash) {
    int result = 0;

    if (FreeFile(File, hHash) != 0) {
        result = 1;
    }

    if (hFind != NULL && *hFind != INVALID_HANDLE_VALUE) {
        if (FindClose(*hFind)) {
            *hFind = INVALID_HANDLE_VALUE;
        }
        else {
            DWORD error = GetLastError();
            PrintWinApiError("FindClose", error);
            result = 1;
        }
    }

    if (hCryptProv != NULL && *hCryptProv != 0) {
        if (CryptReleaseContext(*hCryptProv, 0)) {
            *hCryptProv = 0;
        }
        else {
            DWORD error = GetLastError();
            PrintWinApiError("CryptReleaseContext", error);
            result = 1;
        }
    }

    if (Data != NULL && *Data != NULL) {
        free(*Data);
        *Data = NULL;
    }

    return result;
}


int FileWork(WIN32_FIND_DATA* FindFileData, HANDLE* hFind, HCRYPTPROV* hCryptProv,
    HCRYPTHASH* hHash, FILE** File, char* path, const char* directory,
    int* capasity_Data, res** Data, int* size_Data, DWORD* ERR) {

    int size_data = 0;
    char buff[1024];
    int bytes_read;

    char* Pointer = strrchr(directory, '*');
    if (Pointer == NULL) {
        fprintf(stderr, "Error with strrchr function\n");
        return 1;
    }
    *Pointer = '\0';

    do {
        if (FindFileData->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            continue;
        }
        snprintf(path, MAX_PATH, "%s%s", directory, FindFileData->cFileName);

        *File = fopen(path, "rb");
        if (!*File) {
            fprintf(stderr, "Error opening file %s\n", FindFileData->cFileName);
            continue;
        }

        if (!CryptCreateHash(*hCryptProv, CALG_GR3411_2012_256, 0, 0, hHash)) {
            *ERR = GetLastError();
            char message[MAX_PATH];
            snprintf(message, MAX_PATH, "Error CryptCreateHash with file %s", FindFileData->cFileName);
            PrintWinApiError(message, *ERR);
            return 1;
        }

        while ((bytes_read = (int)fread(buff, 1, 1024, *File)) > 0) {
            if (!CryptHashData(*hHash, buff, (DWORD)bytes_read, 0)) {
                *ERR = GetLastError();
                char message[MAX_PATH];
                snprintf(message, MAX_PATH, "Error CryptHashData with file %s", FindFileData->cFileName);
                PrintWinApiError(message, *ERR);
                return 1;
            }
        }

        if (ferror(*File)) {
            int error = errno;
            fprintf(stderr, "Error reading file %s: %s\n",
                    FindFileData->cFileName, strerror(error));

            if (FreeFile(File, hHash) != 0) {
                return 1;
            }
            continue;
        }

        BYTE hash[32];
        DWORD hash_len = sizeof(hash);

        if (!CryptGetHashParam(*hHash, HP_HASHVAL, hash, &hash_len, 0)) {
            *ERR = GetLastError();
            char message[MAX_PATH];
            snprintf(message, MAX_PATH, "Error CryptGetHashParam with file %s", FindFileData->cFileName);
            PrintWinApiError(message, *ERR);

            if (FreeFile(File, hHash) != 0) {
                return 1;
            }
            continue;
        }


        if (size_data == *capasity_Data) {
            res* tmp = (res*)realloc(*Data, sizeof(res) * (*capasity_Data) * 2);
            if (tmp == NULL) {
                printf("Error reallocating memory\n");
                return 1;
            }
            *Data = tmp;
            (*capasity_Data) *= 2;
        }

        strcpy_s((*Data)[size_data].name, MAX_PATH, FindFileData->cFileName);
        memcpy((*Data)[size_data].hash, hash, 32);
        size_data += 1;

        if (FreeFile(File, hHash) != 0) {
            return 1;
        }

    } while (FindNextFile(*hFind, FindFileData) != 0);

    *ERR = GetLastError();

    if (*ERR != ERROR_NO_MORE_FILES) {
        PrintWinApiError("Error FindNextFile", *ERR);
        return 1;
    }

    *size_Data = size_data;
    return 0;
}


int Compare(const void* a, const void* b) {
    const res* res_a = (const res*)a;
    const res* res_b = (const res*)b;
    return memcmp(res_a->hash, res_b->hash, 32);
}

int FindDirectory(char* directory) {
    GetModuleFileNameA(NULL, directory, MAX_PATH);
    if (strlen(directory) > MAX_PATH || strlen(directory) == 0) {
        DWORD ERR = GetLastError();
        PrintWinApiError("Error with GetModuleFileNameA", ERR);
        return 1;
    }

    char* L = strrchr(directory, '\\');
    if (L == NULL) {
        fprintf(stderr, "Error with strrchr function\n");
        return 1;
    }

    *L = '\0';

    return 0;
}


int main() {
    SetConsoleOutputCP(GetACP());

    WIN32_FIND_DATA FindFileData;
    HANDLE hFind = INVALID_HANDLE_VALUE;
    HCRYPTPROV hCryptProv = 0;
    HCRYPTHASH hHash = 0;

    DWORD ERR = 0;

    FILE* File = NULL;
    char path[MAX_PATH];
    char directory[MAX_PATH];

    if (FindDirectory(directory) != 0) {
        return 1;
    }

    strcat_s(directory, MAX_PATH, "\\*");
    strcpy_s(path, MAX_PATH, directory);

    char* slash = strrchr(path, '*');
    if (slash != NULL) {
        slash[0] = '\0';
    }

    int size_Data = 0;
    int cap = 8;
    int* capasity_Data = &cap;

    res* Data = (res*)malloc(sizeof(res) * (*capasity_Data));
    if (Data == NULL) {
        fprintf(stderr, "Error allocating memory\n");
        return 1;
    }

    if (!CryptAcquireContextA(&hCryptProv, NULL,
        "Crypto-Pro GOST R 34.10-2012 Cryptographic Service Provider",
        PROV_GOST_2012_256,
        CRYPT_VERIFYCONTEXT)) {

        ERR = GetLastError();
        PrintWinApiError("Error Create Contex", ERR);
        FreeAll(&hFind, &hCryptProv, &Data, &File, &hHash);
        return 1;
    }

    hFind = FindFirstFile(directory, &FindFileData);
    if (hFind == INVALID_HANDLE_VALUE) {
        ERR = GetLastError();
        PrintWinApiError("Error FindFirstFile function", ERR);
        FreeAll(&hFind, &hCryptProv, &Data, &File, &hHash);
        return 1;
    }

    if (FileWork(&FindFileData, &hFind, &hCryptProv, &hHash, &File,
        path, directory, capasity_Data, &Data, &size_Data, &ERR) != 0){

        FreeAll(&hFind, &hCryptProv, &Data, &File, &hHash);
        return 1;
    }

    qsort(Data, size_Data, sizeof(res), Compare);

    for (int i = 0; i < size_Data; i++) {
        printf("%s\n", Data[i].name);
        for (int j = 0; j < 32; j++) {
            printf("%02x", Data[i].hash[j]);
        }
        printf("\n\n");
    }

    printf("\n\n");
    printf("End files\n");
    return 0;
}
