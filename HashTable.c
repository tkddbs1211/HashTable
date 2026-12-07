#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_STUDENTS 200
#define NAME_LEN 32
#define MAX_SLOTS 1000
#define SEARCH_REPEAT 10000000

typedef struct {
    int id;
    char name[NAME_LEN];
    char gender;
    int korean;
    int english;
    int math;
    int total;
} Student;

typedef struct {
    int m;
    int s;
    int capacity;
    int (*hash)(int, int);
    int slot[MAX_SLOTS];
} HashTable;

Student students[MAX_STUDENTS];
Student sorted_arr[MAX_STUDENTS];
int keys[MAX_STUDENTS];
int key_count = 0;
int student_count = 0;
long long collision_count = 0;
int max_probe = 0;
int last_probe = 0;
int last_comp = 0;
volatile long long sink = 0;

int load_csv(const char* filename) {
    FILE* fp = fopen(filename, "r");
    if (fp == NULL) {
        return 0;
    }

    char line[256];
    if (fgets(line, sizeof(line), fp) == NULL) {
        fclose(fp);
        return 0;
    }

    while (fgets(line, sizeof(line), fp) != NULL && student_count < MAX_STUDENTS) {
        Student s;
        char gender[8];
        if (sscanf(line, "%d,%31[^,],%7[^,],%d,%d,%d", &s.id, s.name, gender, &s.korean, &s.english, &s.math) == 6) {
            s.gender = gender[0];
            s.total = s.korean + s.english + s.math;
            students[student_count++] = s;
        }
    }

    fclose(fp);
    return 1;
}

int hash_division(int id, int m) {
    return id % m;
}

int hash_mid_square(int id, int m) {
    long long sq = (long long)id * id;
    int mid = (int)((sq / 10000) % 10000);
    return mid % m;
}

int hash_folding(int id, int m) {
    int sum = 0;
    while (id > 0) {
        sum += id % 100;
        id /= 100;
    }
    return sum % m;
}

void init_table(HashTable* t, int m, int s, int (*hash)(int, int)) {
    t->m = m;
    t->s = s;
    t->capacity = m * s;
    t->hash = hash;
    for (int i = 0; i < t->capacity; i++) {
        t->slot[i] = -1;
    }
}

int hash_insert(HashTable* t, int idx) {
    int bucket = t->hash(keys[idx], t->m);
    int pos = bucket * t->s;
    int probe = 0;

    while (probe < t->capacity) {
        probe++;
        if (t->slot[pos] == -1) {
            t->slot[pos] = idx;
            if (probe > max_probe) max_probe = probe;
            return 1;
        }
        collision_count++;
        pos = (pos + 1) % t->capacity;
    }

    if (probe > max_probe) max_probe = probe;
    return 0;
}

void build_table(HashTable* t, int m, int s, int (*hash)(int, int)) {
    init_table(t, m, s, hash);
    collision_count = 0;
    max_probe = 0;
    for (int i = 0; i < key_count; i++) {
        hash_insert(t, i);
    }
}

void use_student_keys() {
    key_count = student_count;
    for (int i = 0; i < student_count; i++) {
        keys[i] = students[i].id;
    }
}

void use_pattern_keys(int step) {
    key_count = student_count;
    for (int i = 0; i < student_count; i++) {
        keys[i] = 100000 + step * i;
    }
}

int hash_search(HashTable* t, int id) {
    int pos = t->hash(id, t->m) * t->s;
    int probe = 0;

    while (probe < t->capacity) {
        probe++;
        int idx = t->slot[pos];
        if (idx == -1) {
            last_probe = probe;
            return -1;
        }
        if (students[idx].id == id) {
            last_probe = probe;
            return idx;
        }
        pos = (pos + 1) % t->capacity;
    }

    last_probe = probe;
    return -1;
}

void swap_student(Student arr[], int a, int b) {
    Student temp = arr[a];
    arr[a] = arr[b];
    arr[b] = temp;
}

int partition_first(Student arr[], int low, int high) {
    int pivot = arr[low].id;
    int i = low + 1;
    int j = high;

    while (1) {
        while (i <= j && arr[i].id <= pivot) {
            i++;
        }

        while (i <= j && arr[j].id >= pivot) {
            j--;
        }

        if (i <= j) {
            swap_student(arr, i, j);
            i++;
            j--;
        }
        else {
            break;
        }
    }

    swap_student(arr, low, j);
    return j;
}

int partition_median3(Student arr[], int low, int high) {
    int mid = low + (high - low) / 2;
    int idx1, idx2, med_idx;

    if (arr[low].id > arr[mid].id) {
        idx1 = mid;
        idx2 = low;
    }
    else {
        idx1 = low;
        idx2 = mid;
    }

    if (arr[idx2].id > arr[high].id) {
        if (arr[idx1].id > arr[high].id) {
            med_idx = idx1;
        }
        else {
            med_idx = high;
        }
    }
    else {
        med_idx = idx2;
    }

    swap_student(arr, low, med_idx);

    return partition_first(arr, low, high);
}

void quick_sort_median3(Student arr[], int low, int high) {
    if (low < high) {
        int pi = partition_median3(arr, low, high);
        quick_sort_median3(arr, low, pi - 1);
        quick_sort_median3(arr, pi + 1, high);
    }
}

int binary_search(Student arr[], int n, int id) {
    int low = 0;
    int high = n - 1;
    int comp = 0;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        comp++;
        if (arr[mid].id == id) {
            last_comp = comp;
            return mid;
        }
        comp++;
        if (arr[mid].id < id) {
            low = mid + 1;
        }
        else {
            high = mid - 1;
        }
    }

    last_comp = comp;
    return -1;
}

void print_distribution(HashTable* t, const char* title) {
    int count[MAX_SLOTS] = { 0 };
    int freq[MAX_STUDENTS + 1] = { 0 };
    int max_count = 0;

    for (int i = 0; i < key_count; i++) {
        count[t->hash(keys[i], t->m)]++;
    }

    for (int b = 0; b < t->m; b++) {
        freq[count[b]]++;
        if (count[b] > max_count) max_count = count[b];
    }

    double mean = (double)key_count / t->m;
    double var = 0;
    for (int b = 0; b < t->m; b++) {
        var += (count[b] - mean) * (count[b] - mean);
    }
    var /= t->m;

    printf("%s (m = %d)\n", title, t->m);
    for (int b = 0; b < t->m; b++) {
        if (b % 10 == 0) printf("  %3d-%3d : ", b, (b + 9 < t->m - 1) ? b + 9 : t->m - 1);
        printf("%d ", count[b]);
        if (b % 10 == 9 || b == t->m - 1) printf("\n");
    }
    printf("  Keys per bucket : ");
    for (int c = 0; c <= max_count; c++) {
        printf("[%d keys: %d buckets] ", c, freq[c]);
    }
    printf("\n  Used Buckets : %d / %d, Max Keys in a Bucket : %d, Variance : %.3f\n\n",
        t->m - freq[0], t->m, max_count, var);
}

int main() {
    if (!load_csv("dataset_id_ascending100_sampled.csv")) {
        printf("Cannot open CSV file.\n");
        return 1;
    }

    printf("Loaded Students : %d\n\n", student_count);

    static HashTable table;
    use_student_keys();

    int pairs[][4] = {
        { 101, 2, 100, 2 },
        { 67, 3, 66, 3 },
        { 53, 4, 52, 4 },
        { 211, 1, 210, 1 }
    };
    int num_pairs = sizeof(pairs) / sizeof(pairs[0]);

    printf("[Experiment 1] Prime vs Non-Prime (Division Method)\n\n");
    printf("Type        m     s     Capacity     Collisions    Max Probe\n");
    printf("-------------------------------------------------------------\n");
    for (int p = 0; p < num_pairs; p++) {
        for (int q = 0; q < 2; q++) {
            int m = pairs[p][q * 2];
            int s = pairs[p][q * 2 + 1];
            build_table(&table, m, s, hash_division);
            printf("%-11s %-5d %-5d %-12d %-13lld %-9d\n", q == 0 ? "Prime" : "Non-Prime", m, s, m * s, collision_count, max_probe);
        }
        printf("\n");
    }

    int steps[] = { 10, 4 };
    printf("[Experiment 1-B] Patterned Keys (100000 + step * i, 100 keys)\n\n");
    printf("Step   Type        m     s     Capacity     Collisions    Max Probe\n");
    printf("--------------------------------------------------------------------\n");
    for (int st = 0; st < 2; st++) {
        use_pattern_keys(steps[st]);
        for (int q = 0; q < 2; q++) {
            int m = pairs[0][q * 2];
            int s = pairs[0][q * 2 + 1];
            build_table(&table, m, s, hash_division);
            printf("%-6d %-11s %-5d %-5d %-12d %-13lld %-9d\n", steps[st], q == 0 ? "Prime" : "Non-Prime", m, s, m * s, collision_count, max_probe);
        }
    }
    printf("\n");
    use_student_keys();

    int M = 101, S = 2;
    const char* names[] = { "Division", "Mid-Square", "Folding" };
    int (*funcs[])(int, int) = { hash_division, hash_mid_square, hash_folding };

    printf("[Experiment 2] Hash Functions (m = %d, s = %d, Capacity = %d)\n\n", M, S, M * S);
    printf("Method       Collisions    Max Probe Length\n");
    printf("--------------------------------------------\n");
    for (int f = 0; f < 3; f++) {
        build_table(&table, M, S, funcs[f]);
        printf("%-12s %-13lld %-16d\n", names[f], collision_count, max_probe);
    }
    printf("\nBucket Key Distribution\n\n");
    for (int f = 0; f < 3; f++) {
        build_table(&table, M, S, funcs[f]);
        print_distribution(&table, names[f]);
    }

    build_table(&table, M, S, hash_division);

    for (int i = 0; i < student_count; i++) sorted_arr[i] = students[i];
    quick_sort_median3(sorted_arr, 0, student_count - 1);

    srand((unsigned int)time(NULL));
    int target = students[rand() % student_count].id;

    int h_idx = hash_search(&table, target);
    int h_probe = last_probe;
    int b_idx = binary_search(sorted_arr, student_count, target);
    int b_comp = last_comp;

    printf("[Experiment 3] Search Performance (Division, m = %d, s = %d)\n\n", M, S);
    if (h_idx == -1 || b_idx == -1 || students[h_idx].id != sorted_arr[b_idx].id) {
        printf("Error: Search result mismatch!\n");
        return 1;
    }

    Student* st = &students[h_idx];
    printf("Search Result\n");
    printf("ID      : %d\n", st->id);
    printf("Name    : %s\n", st->name);
    printf("Korean  : %d\n", st->korean);
    printf("English : %d\n", st->english);
    printf("Math    : %d\n", st->math);
    printf("Total   : %d\n\n", st->total);

    clock_t start, end;

    start = clock();
    for (int r = 0; r < SEARCH_REPEAT; r++) {
        sink += hash_search(&table, target);
    }
    end = clock();
    double h_total = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;

    start = clock();
    for (int r = 0; r < SEARCH_REPEAT; r++) {
        sink += binary_search(sorted_arr, student_count, target);
    }
    end = clock();
    double b_total = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;

    printf("Searches : %d\n\n", SEARCH_REPEAT);
    printf("Method           Total Time(ms)    Average Time(ns)    Probes/Comparisons\n");
    printf("--------------------------------------------------------------------------\n");
    printf("Hash Search      %-17.3f %-19.3f %d\n", h_total, h_total * 1000000.0 / SEARCH_REPEAT, h_probe);
    printf("Binary Search    %-17.3f %-19.3f %d\n\n", b_total, b_total * 1000000.0 / SEARCH_REPEAT, b_comp);

    int rounds = SEARCH_REPEAT / student_count;
    long long h_probe_sum = 0, b_comp_sum = 0;
    for (int i = 0; i < student_count; i++) {
        hash_search(&table, students[i].id);
        h_probe_sum += last_probe;
        binary_search(sorted_arr, student_count, students[i].id);
        b_comp_sum += last_comp;
    }

    start = clock();
    for (int r = 0; r < rounds; r++) {
        for (int i = 0; i < student_count; i++) {
            sink += hash_search(&table, students[i].id);
        }
    }
    end = clock();
    double ha_total = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;

    start = clock();
    for (int r = 0; r < rounds; r++) {
        for (int i = 0; i < student_count; i++) {
            sink += binary_search(sorted_arr, student_count, students[i].id);
        }
    }
    end = clock();
    double ba_total = (double)(end - start) * 1000.0 / CLOCKS_PER_SEC;

    printf("[Supplement] All %d IDs, %d rounds (Searches : %d)\n\n", student_count, rounds, rounds * student_count);
    printf("Method           Total Time(ms)    Average Time(ns)    Avg Probes/Comparisons\n");
    printf("------------------------------------------------------------------------------\n");
    printf("Hash Search      %-17.3f %-19.3f %.2f\n", ha_total, ha_total * 1000000.0 / ((double)rounds * student_count), (double)h_probe_sum / student_count);
    printf("Binary Search    %-17.3f %-19.3f %.2f\n", ba_total, ba_total * 1000000.0 / ((double)rounds * student_count), (double)b_comp_sum / student_count);

    return 0;
}