#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

#define CSV_FILE "medkit.csv"
#define MAX_MEDS 200
#define NAME_LEN 64
#define DATE_LEN 12
#define LINE_SZ 200

typedef struct {
    char name[NAME_LEN];
    int quantity;
    char expiry[DATE_LEN]; /* "YYYY-MM-DD" or "NA" */
} Med;

static Med meds[MAX_MEDS];
static int med_count = 0;

/* ===== minimal helpers ===== */

static void trim(char *s) {
    if (!s) return;
    size_t n = strlen(s);
    while (n && (s[n-1] == '\n' || s[n-1] == '\r' || isspace((unsigned char)s[n-1]))) s[--n] = 0;
}

static int getline_trim(char *buf, int sz) {
    if (!fgets(buf, sz, stdin)) return 0;
    trim(buf);
    return 1;
}

static int find_index(const char *name) {
	int i;
    for (i = 0; i < med_count; ++i) {
        if (strcasecmp(meds[i].name, name) == 0) return i;
    }
    return -1;
}

/* naive expiry check: compares YYYY-MM-DD strings to today's YYYY-MM-DD */
static int is_expired(const char *expiry) {
    if (!expiry || strcmp(expiry, "NA") == 0) return 0;
    time_t t = time(NULL);
    struct tm tm = *localtime(&t);
    char today[DATE_LEN];
    snprintf(today, sizeof(today), "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return strcmp(expiry, today) < 0; /* expiry < today => expired */
}

/* load/save (tiny) */
static void load_data(void) {
    FILE *f = fopen(CSV_FILE, "r");
    if (!f) { med_count = 0; return; }
    med_count = 0;
    char line[LINE_SZ];
    while (fgets(line, sizeof(line), f) && med_count < MAX_MEDS) {
        trim(line);
        if (line[0] == 0) continue;
        char *a = strtok(line, ",");
        char *b = strtok(NULL, ",");
        char *c = strtok(NULL, ",");
        if (!a || !b) continue;
        strncpy(meds[med_count].name, a, NAME_LEN-1);
        meds[med_count].name[NAME_LEN-1] = 0;
        meds[med_count].quantity = atoi(b);
        if (c) strncpy(meds[med_count].expiry, c, DATE_LEN-1);
        else strncpy(meds[med_count].expiry, "NA", DATE_LEN-1);
        meds[med_count].expiry[DATE_LEN-1] = 0;
        med_count++;
    }
    fclose(f);
}

static void save_data(void) {
	int i;
    FILE *f = fopen(CSV_FILE, "w");
    if (!f) return;
    for (i = 0; i < med_count; ++i) {
        fprintf(f, "%s,%d,%s\n", meds[i].name, meds[i].quantity, meds[i].expiry);
    }
    fclose(f);
}

/* ====== Team functions (exactly these) ====== */

/* Member A - add_medicine()
   If medicine exists, increases quantity. Otherwise creates new entry.
*/
void add_medicine(void) {
    char buf[LINE_SZ];
    printf("Add medicine - name: ");
    if (!getline_trim(buf, sizeof(buf))) return;
    if (strlen(buf) == 0) { printf("Name required.\n"); return; }

    int idx = find_index(buf);
    if (idx >= 0) {
        printf("Exists. Current qty = %d. Enter amount to ADD: ", meds[idx].quantity);
        if (!getline_trim(buf, sizeof(buf))) return;
        int add = atoi(buf);
        if (add <= 0) { printf("No change.\n"); return; }
        meds[idx].quantity += add;
        save_data();
        printf("Updated '%s' -> %d\n", meds[idx].name, meds[idx].quantity);
        return;
    }

    if (med_count >= MAX_MEDS) { printf("Storage full.\n"); return; }
    Med m = {0};
    strncpy(m.name, buf, NAME_LEN-1);

    printf("Quantity (integer): ");
    if (!getline_trim(buf, sizeof(buf))) return;
    m.quantity = atoi(buf);

    printf("Expiry (YYYY-MM-DD) or NA: ");
    if (!getline_trim(buf, sizeof(buf))) return;
    if (strlen(buf) == 0) strncpy(m.expiry, "NA", DATE_LEN-1);
    else strncpy(m.expiry, buf, DATE_LEN-1);

    meds[med_count++] = m;
    save_data();
    printf("Added '%s' (%d).\n", m.name, m.quantity);
}

/* Member B - remove_medicine()
   Removes entry by name after confirmation.
*/
void remove_medicine(void) {
	int i;
    char buf[LINE_SZ];
    printf("Remove medicine - name: ");
    if (!getline_trim(buf, sizeof(buf))) return;
    int idx = find_index(buf);
    if (idx < 0) { printf("Not found.\n"); return; }
    printf("Confirm remove '%s'? (y/N): ", meds[idx].name);
    if (!getline_trim(buf, sizeof(buf))) return;
    if (buf[0] != 'y' && buf[0] != 'Y') { printf("Cancelled.\n"); return; }
    for (i = idx; i + 1 < med_count; ++i) meds[i] = meds[i+1];
    med_count--;
    save_data();
    printf("Removed.\n");
}

/* Member C - take_dose()
   Subtracts from quantity (default 1). Warns if expired or negative.
*/
void take_dose(void) {
    char buf[LINE_SZ];
    printf("Record dose - name: ");
    if (!getline_trim(buf, sizeof(buf))) return;
    int idx = find_index(buf);
    if (idx < 0) { printf("Not found.\n"); return; }
    if (is_expired(meds[idx].expiry)) {
        printf("WARNING: expired on %s. Continue? (y/N): ", meds[idx].expiry);
        if (!getline_trim(buf, sizeof(buf))) return;
        if (buf[0] != 'y' && buf[0] != 'Y') { printf("Aborted.\n"); return; }
    }
    printf("Units taken (default 1): ");
    if (!getline_trim(buf, sizeof(buf))) return;
    int taken = atoi(buf);
    if (taken <= 0) taken = 1;
    if (taken >= meds[idx].quantity) {
        meds[idx].quantity = 0;
        printf("Quantity is now 0. Please refill.\n");
    } else {
        meds[idx].quantity -= taken;
        printf("New quantity: %d\n", meds[idx].quantity);
    }
    save_data();
}

/* Member D - list_medicines()
   Prints simple table with expiry status (OK / EXPIRED / NA)
*/
void list_medicines(void) {
	int i;
    if (med_count == 0) { printf("No records.\n"); return; }
    printf("Idx  Name                           Qty  Expiry      Status\n");
    printf("-----------------------------------------------------------\n");
    for (i = 0; i < med_count; ++i) {
        const char *status = strcmp(meds[i].expiry, "NA") == 0 ? "NA" :
                             (is_expired(meds[i].expiry) ? "EXPIRED" : "OK");
        printf("%-4d %-30s %-4d %-11s %s\n",
               i+1, meds[i].name, meds[i].quantity, meds[i].expiry, status);
    }
}

/* Member E - generate_refill_list()
   Shows medicines with quantity <= threshold (default 5).
*/
void generate_refill_list(void) {
	int i;
    char buf[LINE_SZ];
    printf("Refill threshold (default 5): ");
    if (!getline_trim(buf, sizeof(buf))) return;
    int thr = atoi(buf);
    if (thr <= 0) thr = 5;
    int found = 0;
    for (i = 0; i < med_count; ++i) {
        if (meds[i].quantity <= thr) {
            if (!found) {
                printf("Refill list (<= %d):\n", thr);
                found = 1;
            }
            printf("- %s : %d (expiry %s)\n", meds[i].name, meds[i].quantity, meds[i].expiry);
        }
    }
    if (!found) printf("No items need refill (<= %d).\n", thr);
}

/* ===== main menu (tiny) ===== */
int main(void) {
    load_data();
    printf("MedKit simple prototype. %d items loaded.\n", med_count);

    for (;;) {
        printf("\nMenu: 1=List 2=Add 3=Remove 4=TakeDose 5=RefillList 6=Exit\nChoose: ");
        char opt[32];
        if (!getline_trim(opt, sizeof(opt))) break;
        int o = atoi(opt);
        switch (o) {
            case 1: list_medicines(); break;
            case 2: add_medicine(); break;
            case 3: remove_medicine(); break;
            case 4: take_dose(); break;
            case 5: generate_refill_list(); break;
            case 6: printf("Saving and exiting...\n"); save_data(); return 0;
            default: printf("Invalid.\n");
        }
    }

    save_data();
    return 0;
}

