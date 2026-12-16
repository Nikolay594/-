#define _CRT_SECURE_NO_DEPRECATE

#include <stdio.h>
#include <string.h>
#include <locale.h>

#define N 5
#define M 3
#define K 2
#define L 1.0f
#define EPS 1e-6f
#define NAME_LEN 16
#define DATA_FILE "telemetry.txt"
#define STATE_DECREASE -1
#define STATE_NORMAL 0
#define STATE_INCREASE 1

typedef struct {
    char name[NAME_LEN];    /* код компонента */
    float x[N];             /* массив значений метрики */
} Series;

typedef struct {
    int time;               /* номер отсчёта */
    int component;          /* индекс компонента с отклонением */
    int type;               /* код состояния компонента */
    float value;            /* значение показателя Q */
} Incident;

int read_series(const char *filename, Series series[M], int times[N]);
float compute_q(const Series *ptr_series, int index, int k);
int classify_state(float q, float limit);
const char *state_name(int state);
int check_incidents(const Series series[M], const int times[N],
                    Incident *ptr_incidents, int max_incidents);

int main(void) {
    Series series[M];       /* телеметрия компонентов */
    int times[N];           /* номера отсчётов времени */
    Incident incidents[M * N];  /* список зафиксированных инцидентов */
    int inc_count, c, i;    /* число инцидентов и счётчики циклов */
    float q;                /* производный показатель Q */
    int st;                 /* код состояния компонента */

    setlocale(LC_CTYPE, "RUS");

    printf("Программа контроля облачной инфраструктуры.\n");
    printf("Назначение: анализ телеметрии компонентов API, GPU, WEB из файла %s.\n\n", DATA_FILE);

    if (!read_series(DATA_FILE, series, times)) {
        printf("Ошибка чтения данных из файла %s.\n", DATA_FILE);
        return 1;
    }

    printf("Производный показатель Q[i] = X[i] - X[i-%d], L = %.1f\n\n", K, L);
    printf("Состояния: Q < -L -> СНИЖЕНИЕ; |Q| <= L -> НОРМА; Q > L -> РОСТ.\n");
    printf("Правило инцидента: Incident(t) = (state_API != НОРМА) OR (state_GPU != НОРМА) OR (state_WEB != НОРМА).\n\n");

    for (c = 0; c < M; c++) {
        printf("Компонент %s:\n", series[c].name);
        for (i = K; i < N; i++) {
            q = compute_q(&series[c], i, K);
            st = classify_state(q, L);
            printf("  t=%d  X[i]=%.2f  X[i-k]=%.2f  Q=%.2f  %s\n",
                   times[i], series[c].x[i], series[c].x[i - K], q, state_name(st));
        }
        printf("\n");
    }

    inc_count = check_incidents(series, times, incidents, M * N);
    printf("Зафиксировано инцидентов (временных точек с отклонением хотя бы у одного компонента): %d\n", inc_count);

    for (i = 0; i < inc_count; i++) {
        printf("  t=%d: компонент %s, Q=%.2f, состояние %s\n",
               incidents[i].time, series[incidents[i].component].name,
               incidents[i].value, state_name(incidents[i].type));
    }

    return 0;
}


int read_series(const char *filename, Series series[M], int times[N]) {
    FILE *file;
    const char *names[M] = { "API", "GPU", "WEB" };
    int filled[M][N] = { 0 };
    char comp[NAME_LEN];
    int total_records, record_num, c, i, t, ch;
    float x;

    if (filename == NULL || series == NULL || times == NULL) {
        return 0;
    }

    file = fopen(filename, "r");
    if (file == NULL) {
        printf("Не удалось открыть файл %s\n", filename);
        return 0;
    }

    for (c = 0; c < M; c++) {
        strcpy(series[c].name, names[c]);
        for (i = 0; i < N; i++) {
            series[c].x[i] = 0.0f;
        }
    }
    for (i = 0; i < N; i++) {
        times[i] = 0;
    }

    total_records = 0;
    record_num = 0;

    while (fscanf(file, "%15s", comp) == 1) {
        record_num++;

        if (fscanf(file, "%d %f", &t, &x) != 2) {
            printf("Ошибка в записи %d: неверный формат (<компонент> <T> <X>)\n", record_num);
            fclose(file);
            return 0;
        }

        ch = fgetc(file);
        while (ch == ' ' || ch == '\t' || ch == '\r') {
            ch = fgetc(file);
        }
        if (ch != '\n' && ch != EOF) {
            printf("Ошибка в записи %d: лишние символы в строке\n", record_num);
            fclose(file);
            return 0;
        }

        if (t < 1 || t > N) {
            printf("Ошибка в записи %d: время T=%d вне диапазона 1..%d\n", record_num, t, N);
            fclose(file);
            return 0;
        }
        c = -1;
        for (i = 0; i < M; i++) {
            if (strcmp(comp, names[i]) == 0) {
                c = i;
                break;
            }
        }
        if (c < 0) {
            printf("Ошибка в записи %d: неизвестный компонент '%s'\n", record_num, comp);
            fclose(file);
            return 0;
        }
        if (filled[c][t - 1]) {
            printf("Ошибка в записи %d: дубликат (%s, T=%d)\n", record_num, comp, t);
            fclose(file);
            return 0;
        }
        filled[c][t - 1] = 1;
        series[c].x[t - 1] = x;
        times[t - 1] = t;
        total_records++;
    }

    fclose(file);
    if (total_records == 0) {
        printf("Ошибка: файл пуст или не содержит корректных записей\n");
        return 0;
    }
    if (total_records != M * N) {
        printf("Ошибка: ожидалось %d записей, получено %d\n", M * N, total_records);
        for (c = 0; c < M; c++) {
            for (i = 0; i < N; i++) {
                if (!filled[c][i]) {
                    printf("  Отсутствует: компонент %s, T=%d\n", names[c], i + 1);
                }
            }
        }
        return 0;
    }

    return 1;
}


float compute_q(const Series *ptr_series, int index, int k) {
    if (ptr_series == NULL || k <= 0 || index - k < 0 || index >= N) {
        return 0.0f;
    }

    return ptr_series->x[index] - ptr_series->x[index - k];
}


int classify_state(float q, float limit) {
    if (q < -limit - EPS) {
        return STATE_DECREASE;
    } else if (q > limit + EPS) {
        return STATE_INCREASE;
    }
    return STATE_NORMAL;
}


const char *state_name(int state) {
    const char *result;

    switch (state) {
    case STATE_DECREASE:
        result = "СНИЖЕНИЕ";
        break;
    case STATE_INCREASE:
        result = "РОСТ";
        break;
    case STATE_NORMAL:
    default:
        result = "НОРМА";
        break;
    }

    return result;
}

int check_incidents(const Series series[M], const int times[N],
                    Incident *ptr_incidents, int max_incidents) {
    int found, i, c, abnormal, first_component, first_type, st;
    float first_q, q;

    if (series == NULL || times == NULL || ptr_incidents == NULL || max_incidents <= 0) {
        return 0;
    }

    found = 0;
    for (i = K; i < N; i++) {
        abnormal = 0;
        first_component = -1;
        first_type = STATE_NORMAL;
        first_q = 0.0f;

        for (c = 0; c < M; c++) {
            q = compute_q(&series[c], i, K);
            st = classify_state(q, L);

            if (st != STATE_NORMAL) {
                abnormal = 1;
                if (first_component < 0) {
                    first_component = c;
                    first_type = st;
                    first_q = q;
                }
            }
        }

        if (abnormal && found < max_incidents) {
            ptr_incidents[found].time = times[i];
            ptr_incidents[found].component = first_component;
            ptr_incidents[found].type = first_type;
            ptr_incidents[found].value = first_q;
            found++;
        }
    }

    return found;
}
