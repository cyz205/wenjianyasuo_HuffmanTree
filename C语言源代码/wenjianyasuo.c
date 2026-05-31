#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define MAX_CHAR 256
#define MAX_NODE 512
#define MAX_PATH_LEN 260

typedef struct HuffmanNode {
    unsigned char ch;
    int weight;
    int parent, lc, rc;
} HuffmanNode;

typedef struct HuffmanCode {
    char code[MAX_CHAR];
    int codeLen;
} HuffmanCode;

HuffmanNode tree[MAX_NODE];
HuffmanCode codeTable[MAX_CHAR];
int count[MAX_CHAR] = { 0 };
int char_num = 0;

void InitHuffmanTree() {
    for (int i = 0; i < MAX_NODE; i++) {
        tree[i].ch = 0;
        tree[i].weight = 0;
        tree[i].parent = tree[i].lc = tree[i].rc = -1;
    }
    memset(count, 0, sizeof(count));
    memset(codeTable, 0, sizeof(codeTable));
    char_num = 0;
}

void SelectMin(int n, int* min1, int* min2) {
    *min1 = *min2 = -1;
    for (int i = 0; i < n; i++) {
        if (tree[i].parent != -1) continue;
        if (*min1 == -1)
            *min1 = i;
        else if (*min2 == -1)
            *min2 = i;
        else {
            if (tree[i].weight < tree[*min1].weight) {
                *min2 = *min1;
                *min1 = i;
            } else if (tree[i].weight < tree[*min2].weight) {
                *min2 = i;
            }
        }
    }
}

void CreateHuffmanTree() {
    int j = 0;
    for (int i = 0; i < MAX_CHAR; i++) {
        if (count[i] > 0) {
            tree[j].ch = (unsigned char)i;
            tree[j].weight = count[i];
            j++;
        }
    }
    char_num = j;
    int totalNode = 2 * char_num - 1;
    for (int i = char_num; i < totalNode; i++) {
        int min1, min2;
        SelectMin(i, &min1, &min2);
        tree[min1].parent = i;
        tree[min2].parent = i;
        tree[i].lc = min1;
        tree[i].rc = min2;
        tree[i].weight = tree[min1].weight + tree[min2].weight;
    }
}

void CreateHuffmanCode() {
    char tmp[MAX_CHAR];
    for (int i = 0; i < char_num; i++) {
        int idx = 0;
        int p = i;
        unsigned char curCh = tree[i].ch;
        while (tree[p].parent != -1) {
            int k = tree[p].parent;
            if (tree[k].lc == p)
                tmp[idx++] = '0';
            else
                tmp[idx++] = '1';
            p = k;
        }
        codeTable[curCh].codeLen = idx;
        for (int j = 0; j < idx; j++)
            codeTable[curCh].code[j] = tmp[idx - j - 1];
        codeTable[curCh].code[idx] = '\0';
    }
}

long ReadFileAndCount(const char* filename) {
    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        printf("[ERR] Failed to open file: %s\n", filename);
        return -1;
    }
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (size <= 0) {
        fclose(fp);
        printf("[WARN] Empty file\n");
        return 0;
    }
    unsigned char* buf = (unsigned char*)malloc(size);
    fread(buf, 1, size, fp);
    fclose(fp);
    for (long i = 0; i < size; i++)
        count[buf[i]]++;
    free(buf);
    return size;
}

int CompressFile(const char* src_path, const char* dst_path) {
    InitHuffmanTree();
    long src_size = ReadFileAndCount(src_path);
    if (src_size == -1) return -1;
    if (src_size == 0) {
        FILE* f_dst = fopen(dst_path, "wb");
        if (f_dst) fclose(f_dst);
        printf("[INFO] Empty file compressed\n");
        return 0;
    }

    CreateHuffmanTree();
    CreateHuffmanCode();

    FILE* f_src = fopen(src_path, "rb");
    FILE* f_dst = fopen(dst_path, "wb");
    if (!f_src || !f_dst) {
        printf("[ERR] Failed to open files\n");
        if (f_src) fclose(f_src);
        if (f_dst) fclose(f_dst);
        return -1;
    }

    fwrite(count, sizeof(int), MAX_CHAR, f_dst);
    fwrite(&src_size, sizeof(long), 1, f_dst);

    unsigned char buf = 0;
    int bit_cnt = 0;
    unsigned char ch;
    while (fread(&ch, 1, 1, f_src) == 1) {
        int len = codeTable[ch].codeLen;
        char* code = codeTable[ch].code;
        for (int j = 0; j < len; j++) {
            buf <<= 1;
            if (code[j] == '1') buf |= 1;
            bit_cnt++;
            if (bit_cnt == 8) {
                fwrite(&buf, 1, 1, f_dst);
                buf = 0;
                bit_cnt = 0;
            }
        }
    }
    if (bit_cnt > 0) {
        buf <<= (8 - bit_cnt);
        fwrite(&buf, 1, 1, f_dst);
    }

    long compressed_size = ftell(f_dst);
    fclose(f_src);
    fclose(f_dst);

    printf("[INFO] Original: %ld bytes | Compressed: %ld bytes | Ratio: %.2f%%\n",
           src_size, compressed_size, (double)compressed_size / src_size * 100);
    return 0;
}

int DecompressFile(const char* src_path, const char* dst_path) {
    InitHuffmanTree();
    DWORD start_time = GetTickCount();

    FILE* f_src = fopen(src_path, "rb");
    FILE* f_dst = fopen(dst_path, "wb");
    if (!f_src || !f_dst) {
        printf("[ERR] Failed to open files for decompression\n");
        return -1;
    }

    fread(count, sizeof(int), MAX_CHAR, f_src);
    long src_size;
    fread(&src_size, sizeof(long), 1, f_src);
    if (src_size <= 0) {
        fclose(f_src);
        fclose(f_dst);
        return 0;
    }

    CreateHuffmanTree();
    int root = 2 * char_num - 2;
    int current = root;
    long write_cnt = 0;
    unsigned char buf;

    while (fread(&buf, 1, 1, f_src) == 1 && write_cnt < src_size) {
        for (int i = 7; i >= 0 && write_cnt < src_size; i--) {
            if ((buf >> i) & 1)
                current = tree[current].rc;
            else
                current = tree[current].lc;

            if (tree[current].lc == -1 && tree[current].rc == -1) {
                fwrite(&tree[current].ch, 1, 1, f_dst);
                write_cnt++;
                current = root;
            }
        }
    }

    fclose(f_src);
    fclose(f_dst);
    DWORD end_time = GetTickCount();

    printf("[INFO] Restored: %ld bytes | Time: %lu ms\n", write_cnt, end_time - start_time);
    return 0;
}

typedef struct {
    char* rel_path;
    unsigned char* data;
    int data_len;
} FolderEntry;

static void freeFolderEntries(FolderEntry* entries, int count) {
    for (int i = 0; i < count; i++) {
        free(entries[i].rel_path);
        free(entries[i].data);
    }
    free(entries);
}

static int collectFolderFiles(const char* base_dir, const char* current_rel,
                             FolderEntry** out_entries, int* out_count) {
    char pattern[MAX_PATH_LEN];
    snprintf(pattern, sizeof(pattern), "%s\\*", base_dir);
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA(pattern, &findData);
    if (hFind == INVALID_HANDLE_VALUE) return -1;

    FolderEntry* entries = NULL;
    int count = 0;

    do {
        if (strcmp(findData.cFileName, ".") == 0 || strcmp(findData.cFileName, "..") == 0)
            continue;

        char full_path[MAX_PATH_LEN];
        snprintf(full_path, sizeof(full_path), "%s\\%s", base_dir, findData.cFileName);
        char rel_path[MAX_PATH_LEN];

        if (strlen(current_rel) == 0) {
            snprintf(rel_path, sizeof(rel_path), "%s", findData.cFileName);
        } else {
            snprintf(rel_path, sizeof(rel_path), "%s\\%s", current_rel, findData.cFileName);
        }

        if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            int sub_count;
            FolderEntry* sub_entries = NULL;
            collectFolderFiles(full_path, rel_path, &sub_entries, &sub_count);
            if (sub_count > 0) {
                entries = (FolderEntry*)realloc(entries, (count + sub_count) * sizeof(FolderEntry));
                memcpy(entries + count, sub_entries, sub_count * sizeof(FolderEntry));
                count += sub_count;
                free(sub_entries);
            }
        } else {
            FILE* f = fopen(full_path, "rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long size = ftell(f);
                fseek(f, 0, SEEK_SET);
                unsigned char* data = (unsigned char*)malloc(size);
                fread(data, 1, size, f);
                fclose(f);

                entries = (FolderEntry*)realloc(entries, (count + 1) * sizeof(FolderEntry));
                entries[count].rel_path = _strdup(rel_path);
                entries[count].data = data;
                entries[count].data_len = (int)size;
                count++;
            }
        }
    } while (FindNextFileA(hFind, &findData));
    FindClose(hFind);

    *out_entries = entries;
    *out_count = count;
    return 0;
}

static unsigned char* packFolderEntries(FolderEntry* entries, int count, size_t* out_size) {
    size_t total = 4;
    for (int i = 0; i < count; i++) {
        int path_len = (int)strlen(entries[i].rel_path);
        total += 4 + path_len + 4 + entries[i].data_len;
    }
    unsigned char* buf = (unsigned char*)malloc(total);
    if (!buf) return NULL;
    unsigned char* p = buf;
    *(int*)p = count;
    p += 4;

    for (int i = 0; i < count; i++) {
        int path_len = (int)strlen(entries[i].rel_path);
        *(int*)p = path_len;
        p += 4;
        memcpy(p, entries[i].rel_path, path_len);
        p += path_len;
        *(int*)p = entries[i].data_len;
        p += 4;
        memcpy(p, entries[i].data, entries[i].data_len);
        p += entries[i].data_len;
    }
    *out_size = total;
    return buf;
}

static void createDirectories(const char* path) {
    char tempPath[MAX_PATH_LEN];
    strcpy(tempPath, path);
    int len = strlen(tempPath);
    for (int i = 0; i < len; i++) {
        if (tempPath[i] == '\\') {
            tempPath[i] = '\0';
            CreateDirectoryA(tempPath, NULL);
            tempPath[i] = '\\';
        }
    }
    CreateDirectoryA(tempPath, NULL);
}

static int unpackFolderEntries(const unsigned char* data, size_t size, const char* dest_dir) {
    const unsigned char* p = data;
    if (size < 4) return -1;
    int fileCnt = *(int*)p;
    p += 4;

    for (int i = 0; i < fileCnt; i++) {
        int pathLen = *(int*)p;
        p += 4;
        char* relPath = (char*)malloc(pathLen + 1);
        memcpy(relPath, p, pathLen);
        relPath[pathLen] = '\0';
        p += pathLen;

        int dataLen = *(int*)p;
        p += 4;

        char fullPath[MAX_PATH_LEN];
        snprintf(fullPath, sizeof(fullPath), "%s\\%s", dest_dir, relPath);
        char* lastSlash = strrchr(fullPath, '\\');
        if (lastSlash) {
            *lastSlash = '\0';
            createDirectories(fullPath);
            *lastSlash = '\\';
        }
        FILE* out = fopen(fullPath, "wb");
        if (out) {
            fwrite(p, 1, dataLen, out);
            fclose(out);
        }
        p += dataLen;
        free(relPath);
    }
    return 0;
}

int CompressFolder(const char* folder_path, const char* output_path) {
    FolderEntry* entries = NULL;
    int fileCount = 0;
    if (collectFolderFiles(folder_path, "", &entries, &fileCount) != 0 || fileCount == 0) {
        printf("[WARN] No files in folder\n");
        if (entries) freeFolderEntries(entries, fileCount);
        return -1;
    }
    size_t rawSize;
    unsigned char* packData = packFolderEntries(entries, fileCount, &rawSize);
    freeFolderEntries(entries, fileCount);
    if (!packData) return -1;

    char tempPath[MAX_PATH_LEN];
    snprintf(tempPath, sizeof(tempPath), "%s.tmp", output_path);
    FILE* tempFp = fopen(tempPath, "wb");
    if (!tempFp) {
        free(packData);
        return -1;
    }
    fwrite(packData, 1, rawSize, tempFp);
    fclose(tempFp);
    free(packData);

    int res = CompressFile(tempPath, output_path);
    remove(tempPath);
    if (res == 0) printf("[INFO] Folder compressed successfully\n");
    return res;
}

int DecompressFolder(const char* archive_path, const char* dest_dir) {
    char tempPath[MAX_PATH_LEN];
    snprintf(tempPath, sizeof(tempPath), "%s.tmp", archive_path);
    int res = DecompressFile(archive_path, tempPath);
    if (res != 0) {
        remove(tempPath);
        return -1;
    }
    FILE* tempFp = fopen(tempPath, "rb");
    if (!tempFp) {
        remove(tempPath);
        return -1;
    }
    fseek(tempFp, 0, SEEK_END);
    long fileSize = ftell(tempFp);
    fseek(tempFp, 0, SEEK_SET);
    unsigned char* dataBuf = (unsigned char*)malloc(fileSize);
    fread(dataBuf, 1, fileSize, tempFp);
    fclose(tempFp);
    remove(tempPath);

    res = unpackFolderEntries(dataBuf, fileSize, dest_dir);
    free(dataBuf);
    if (res == 0) printf("[INFO] Folder decompressed successfully\n");
    return res;
}

int main() {
    int choice;
    char src[512], dst[512];
    while (1) {
        printf("\n==== Huffman Compression System ====\n");
        printf("1. Compress File\n");
        printf("2. Decompress File\n");
        printf("3. Compress Folder\n");
        printf("4. Decompress Folder\n");
        printf("5. Exit\n");
        printf("Enter choice: ");
        scanf("%d", &choice);
        getchar();

        switch (choice) {
        case 1:
            printf("Source file path: ");
            fgets(src, sizeof(src), stdin);
            src[strcspn(src, "\n")] = 0;
            printf("Output archive path: ");
            fgets(dst, sizeof(dst), stdin);
            dst[strcspn(dst, "\n")] = 0;
            CompressFile(src, dst);
            break;
        case 2:
            printf("Archive path: ");
            fgets(src, sizeof(src), stdin);
            src[strcspn(src, "\n")] = 0;
            printf("Output file path: ");
            fgets(dst, sizeof(dst), stdin);
            dst[strcspn(dst, "\n")] = 0;
            DecompressFile(src, dst);
            break;
        case 3:
            printf("Source folder path: ");
            fgets(src, sizeof(src), stdin);
            src[strcspn(src, "\n")] = 0;
            printf("Output archive path: ");
            fgets(dst, sizeof(dst), stdin);
            dst[strcspn(dst, "\n")] = 0;
            CompressFolder(src, dst);
            break;
        case 4:
            printf("Archive path: ");
            fgets(src, sizeof(src), stdin);
            src[strcspn(src, "\n")] = 0;
            printf("Output folder path: ");
            fgets(dst, sizeof(dst), stdin);
            dst[strcspn(dst, "\n")] = 0;
            DecompressFolder(src, dst);
            break;
        case 5:
            printf("Exiting...\n");
            return 0;
        default:
            printf("Invalid choice\n");
            break;
        }
    }
    return 0;
}