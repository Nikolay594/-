#include <stdio.h>
#include <locale.h>

#define N 5
#define M 3
#define K 2
#define L 1.0f
#define EPS 1e-6f

typedef struct {
    const char* name;
    float x[N];
} Series;

typedef struct {
    int time;
    int type;
    float value;
} Incident;

static void print_greeting(void);
static void load_test_data(Series series[M], int times[N]);
static float compute_q(const Series *s, int i, int k);
static int classify_q(float q, float limit);
static const char* state_to_string(int s);
static int check_incident(const Series *s, int times[N], Incident *out_incidents, int max_incidents);

int main(void) {
    Series series[M];
    int times[N];
    Incident incidents[M * N];
    int inc_count = 0;

    setlocale(LC_ALL, "");

    print_greeting();
    load_test_data(series, times);

    printf("Производный показатель Q[i] = X[i] - X[i-%d], L = %.1f\n\n", K, L);
    for (int c = 0; c < M; c++) {
        printf("Компонент %s:\n", series[c].name);
        for (int i = K; i < N; i++) {
            float q = compute_q(&series[c], i, K);
            int st = classify_q(q, L);
            printf("  t=%d  X[i]=%.2f  X[i-k]=%.2f  Q=%.2f  %s\n",
                   times[i], series[c].x[i], series[c].x[i - K],
                   q, state_to_string(st));
        }
        inc_count += check_incident(&series[c], times, incidents + inc_count, (M * N) - inc_count);
        printf("\n");
    }

    printf("Зафиксировано инцидентов: %d\n", inc_count);
    return 0;
}

static void print_greeting(void) {
    printf("Программа контроля облачной инфраструктуры.\n");
    printf("Анализ телеметрии компонентов API, GPU, WEB.\n\n");
}

static void load_test_data(Series series[M], int times[N]) {
    Series init_series[M] = {
        { "API", { 43.7f, 44.2f, 44.7f, 50.6f, 51.1f } },
        { "GPU", { 53.8f, 57.2f, 55.2f, 53.2f, 51.2f } },
        { "WEB", { 32.0f, 31.3f, 30.6f, 35.2f, 34.5f } },
    };
    int init_times[N] = { 1, 2, 3, 4, 5 };

    for (int c = 0; c < M; c++) {
        series[c] = init_series[c];
    }
    for (int i = 0; i < N; i++) {
        times[i] = init_times[i];
    }
}

static float compute_q(const Series *s, int i, int k) {
    if (s == NULL || i - k < 0) {
        return 0.0f;
    }
    return s->x[i] - s->x[i - k];
}

static int classify_q(float q, float limit) {
    if (q < -limit - EPS) return -1;
    if (q > limit + EPS) return 1;
    return 0;
}

static const char* state_to_string(int s) {
    if (s < 0) return "СНИЖЕНИЕ";
    if (s > 0) return "РОСТ";
    return "НОРМА";
}

static int check_incident(const Series *s, int times[N], Incident *out_incidents, int max_incidents) {
    int found = 0;
    if (s == NULL || out_incidents == NULL || max_incidents <= 0) {
        return 0;
    }
    for (int i = K; i < N; i++) {
        float q = compute_q(s, i, K);
        int st = classify_q(q, L);
        if (st != 0 && found < max_incidents) {
            out_incidents[found].time = times[i];
            out_incidents[found].type = st;
            out_incidents[found].value = q;
            found++;
        }
    }
    return found;
}
