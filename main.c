#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include <wincrypt.h>
#include <WinCryptEx.h>

typedef struct res {
    char name[MAX_PATH];
    BYTE hash[32];
}res;

void PrintWinApiError(const char* context, const DWORD err) {
    fprintf(stderr, "Error with %s\n Code: %u\n\n",context, (unsigned)err);

}

void FreeAll(HANDLE hFind, HCRYPTPROV hCryptProv, res** Data, FILE* File, HCRYPTHASH hHash) {
    if (hFind != INVALID_HANDLE_VALUE) {
        FindClose(hFind);
    }
    if (hHash != 0) {
        CryptDestroyHash(hHash);
    }
    if (hCryptProv != 0) {
        CryptReleaseContext(hCryptProv, 0);
    }
    if (*Data != NULL) {
        free(*Data);
    }
    if (File != NULL) {
        fclose(File);
    }
}



int FileWork(WIN32_FIND_DATA* FindFileData, HANDLE hFind, HCRYPTPROV hCryptProv,
    HCRYPTHASH hHash, char* path, const char* directory, res** Data, int* size_Data, DWORD *ERR) {

    int capasity_Data = 8;
    int size_data = 0;
    char buff[256];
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

        FILE* File = NULL;
        File = fopen(path, "rb");
        if (!File) {
            fprintf(stderr, "Error opening file %s\n", FindFileData->cFileName);
            continue;
        }

        if (!CryptCreateHash(hCryptProv, CALG_GR3411_2012_256, 0, 0, &hHash)) {
            *ERR = GetLastError();
            char message[MAX_PATH];
            snprintf(message, MAX_PATH, "Error CryptCreateHash with file %s", FindFileData->cFileName);
            PrintWinApiError(message, *ERR);
            FreeAll(hFind, hCryptProv, Data, File, hHash);
            return 1;
        }

        while ((bytes_read = fread(buff, 1, 256, File)) > 0) {
            if (!CryptHashData(hHash, buff, bytes_read, 0)) {
                *ERR = GetLastError();
                char message[MAX_PATH];
                snprintf(message, MAX_PATH, "Error CryptHashData with file %s", FindFileData->cFileName);
                PrintWinApiError(message, *ERR);
                FreeAll(hFind, hCryptProv, Data, File, hHash);
                return 1;
            }
        }

        BYTE hash[32];
        DWORD hash_len = sizeof(hash);
        if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hash_len, 0)) {
            DWORD ERR = GetLastError();
            char message[MAX_PATH];
            snprintf(message, MAX_PATH, "Error CryptGetHashParam with file %s", FindFileData->cFileName);
            PrintWinApiError(message, ERR);
            continue;
        }


        if ((size_data) == capasity_Data) {
            res* tmp = (res*)realloc(*Data, sizeof(res) * capasity_Data * 2);
            if (tmp == NULL) {
                FreeAll(hFind, hCryptProv, Data, File, hHash);
                printf("Error reallocating memory\n");
                return 1;
            }
            *Data = tmp;
            capasity_Data *= 2;
        }

        strcpy_s((*Data)[(size_data)].name, MAX_PATH, FindFileData->cFileName);
        memcpy((*Data)[(size_data)].hash, hash, 32);
        size_data += 1;

        CryptDestroyHash(hHash);
        fclose(File);
    }while (FindNextFile(hFind, FindFileData) != 0);
    *size_Data = size_data;
    return 1;
}

int Compare(const void* a, const void* b){
     const res* res_a = (const res*)a;
     const res* res_b = (const res*)b;
     return(memcmp(res_a->hash, res_b->hash, 32));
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



}

int main() {

    SetConsoleOutputCP(GetACP());

    WIN32_FIND_DATA FindFileData;
    HANDLE hFind;
    HCRYPTPROV hCryptProv;
    HCRYPTHASH hHash = 0;

    DWORD ERR;

    FILE *File = NULL;
    char path[MAX_PATH];
    char directory[MAX_PATH];

    FindDirectory(directory);
    strcat_s(directory, MAX_PATH, "\\*");
    strcpy_s(path, MAX_PATH, directory);
    char *slash = strrchr(path, '*');
    if (slash != NULL) {
        slash[0] = '\0';
    }


    int size_Data = 0;
    int capasity_Data = 8;
    res* Data = (res*)malloc(sizeof(res) * 8);
    if (Data == NULL) {
        fprintf(stderr, "Error allocating memory\n");
        return 1;
    }

    if (!CryptAcquireContextA(&hCryptProv,NULL,"Crypto-Pro GOST R 34.10-2012 Cryptographic Service Provider",
    PROV_GOST_2012_256,
    CRYPT_VERIFYCONTEXT)) {
        DWORD ERR = GetLastError();
        PrintWinApiError("Error Create Contex", ERR);
        CryptReleaseContext(hCryptProv, 0);
        free(Data);
        return 1;
    }

    hFind = FindFirstFile(directory, &FindFileData);
    if (hFind == INVALID_HANDLE_VALUE) {
        DWORD ERR = GetLastError();
        PrintWinApiError("Error FindFirstFile function", ERR);
        CryptReleaseContext(hCryptProv, 0);
        free(Data);
        return 1;
    }



    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);

    FileWork(&FindFileData, hFind, hCryptProv, hHash, path, directory, &Data, &size_Data, &ERR);

    QueryPerformanceCounter(&end);

    double elapsed = (double)(end.QuadPart - start.QuadPart)
                     / frequency.QuadPart;

    fprintf(stderr, "Execution time: %.6f seconds\n", elapsed);
    fprintf(stderr, "Execution time: %.3f milliseconds\n",
            elapsed * 1000.0);


    ERR = GetLastError();
    if (ERR != ERROR_NO_MORE_FILES) {
        PrintWinApiError("Error FindNextFile", ERR);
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
    FreeAll(hFind, hCryptProv, &Data, File, hHash);

    return 0;
}