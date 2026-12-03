#include <stdio.h>
#include <stddef.h>
#include <locale.h>

#define N 5
#define M 3
#define K 2
#define L 1.0f
#define EPS 1e-6f

typedef enum {
    STATE_DECREASE = -1,
    STATE_NORMAL   =  0,
    STATE_INCREASE =  1
} StateCode;

typedef struct {
    const char* name;
    float x[N];
} Series;

typedef struct {
    int time;
    int component;
    StateCode type;
    float value;
} Incident;

static const Series TEST_SERIES[M] = {
    { "API", { 43.7f, 44.2f, 44.7f, 50.6f, 51.1f } },
    { "GPU", { 53.8f, 57.2f, 55.2f, 53.2f, 51.2f } },
    { "WEB", { 32.0f, 31.3f, 30.6f, 35.2f, 34.5f } }
};

static const int TEST_TIMES[N] = { 1, 2, 3, 4, 5 };

static int read_series(Series series[M], int times[N]);
static float compute_q(const Series *s, int i, int k);
static StateCode classify_state(float q, float limit);
static const char* state_name(StateCode s);
static int check_incidents(const Series series[M], const int times[N],
                           Incident *out_incidents, int max_incidents);

int main(void) {
    Series series[M];
    int times[N];
    Incident incidents[M * N];
    int inc_count = 0;
    int c, i;
    float q;
    StateCode st;

    setlocale(LC_ALL, "");

    printf("Программа контроля облачной инфраструктуры.\n");
    printf("Анализ телеметрии компонентов API, GPU, WEB.\n\n");

    if (!read_series(series, times)) {
        printf("Ошибка чтения данных.\n");
        return 1;
    }

    printf("Производный показатель Q[i] = X[i] - X[i-%d], L = %.1f\n\n", K, L);
    printf("Состояния: Q < -L -> СНИЖЕНИЕ; |Q| <= L -> НОРМА; Q > L -> РОСТ.\n");
    printf("Правило инцидента: Incident(t) = (state_API != НОРМА) OR "
           "(state_GPU != НОРМА) OR (state_WEB != НОРМА).\n\n");

    for (c = 0; c < M; c++) {
        printf("Компонент %s:\n", series[c].name);
        for (i = K; i < N; i++) {
            q = compute_q(&series[c], i, K);
            st = classify_state(q, L);

            printf("  t=%d  X[i]=%.2f  X[i-k]=%.2f  Q=%.2f  %s\n",
                   times[i], series[c].x[i], series[c].x[i - K],
                   q, state_name(st));
        }
        printf("\n");
    }

    inc_count = check_incidents(series, times, incidents, M * N);

    printf("Зафиксировано инцидентов (временных точек с отклонением "
           "хотя бы у одного компонента): %d\n", inc_count);

    for (i = 0; i < inc_count; i++) {
        printf("  t=%d: компонент %s, Q=%.2f, состояние %s\n",
               incidents[i].time,
               series[incidents[i].component].name,
               incidents[i].value,
               state_name(incidents[i].type));
    }

    return 0;
}

static int read_series(Series series[M], int times[N]) {
    int c;
    int i;

    if (series == NULL || times == NULL) {
        return 0;
    }

    for (c = 0; c < M; c++) {
        series[c] = TEST_SERIES[c];
    }

    for (i = 0; i < N; i++) {
        times[i] = TEST_TIMES[i];
    }

    return 1;
}

static float compute_q(const Series *s, int i, int k) {
    if (s == NULL || i - k < 0 || i >= N) {
        return 0.0f;
    }

    return s->x[i] - s->x[i - k];
}

static StateCode classify_state(float q, float limit) {
    if (q < -limit - EPS) {
        return STATE_DECREASE;
    }
    if (q > limit + EPS) {
        return STATE_INCREASE;
    }
    return STATE_NORMAL;
}

static const char* state_name(StateCode s) {
    switch (s) {
        case STATE_DECREASE:
            return "СНИЖЕНИЕ";
        case STATE_INCREASE:
            return "РОСТ";
        case STATE_NORMAL:
        default:
            return "НОРМА";
    }
}

static int check_incidents(const Series series[M], const int times[N],
                           Incident *out_incidents, int max_incidents) {
    int found = 0;
    int i, c;
    int abnormal;
    int first_component;
    StateCode first_type;
    float first_q;

    if (series == NULL || times == NULL ||
        out_incidents == NULL || max_incidents <= 0) {
        return 0;
    }

    for (i = K; i < N; i++) {
        abnormal = 0;
        first_component = -1;
        first_type = STATE_NORMAL;
        first_q = 0.0f;

        for (c = 0; c < M; c++) {
            float q = compute_q(&series[c], i, K);
            StateCode st = classify_state(q, L);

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
            out_incidents[found].time = times[i];
            out_incidents[found].component = first_component;
            out_incidents[found].type = first_type;
            out_incidents[found].value = first_q;
            found++;
        }
    }

    return found;
}
