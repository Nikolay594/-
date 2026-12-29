#define _CRT_SECURE_NO_DEPRECATE

#include <stdio.h>
#include <string.h>
#include "telemetry.h"

//считывает телеметрию из файла и проверяет корректность данных
ReadInfo read_series(const char *filename, Series series[M])
{
    FILE *file;
    ReadInfo info = { READ_OK, 0, 0 };
    const char *names[M] = { "API", "GPU", "WEB" };
    int filled[M][N] = { 0 };
    char comp[NAME_LEN];
    int total_records, record_num, c, i, t, ch;
    float x;

    if (filename == NULL || series == NULL) {
        info.status = READ_ERR_ARGS;
        return info;
    }

    file = fopen(filename, "r");
    if (file == NULL) {
        info.status = READ_ERR_OPEN;
        return info;
    }

    for (c = 0; c < M; c++) {
        strcpy(series[c].name, names[c]);
        for (i = 0; i < N; i++) {
            series[c].x[i] = 0.0f;
        }
    }

    total_records = 0;
    record_num = 0;

    while (record_num <= M * N && fscanf(file, "%15s", comp) == 1) {
        record_num++;
        info.record_num = record_num;

        if (record_num > M * N) {
            fclose(file);
            info.total = total_records;
            info.status = READ_ERR_OVERFLOW;
            return info;
        }

        if (fscanf(file, "%d %f", &t, &x) != 2) {
            fclose(file);
            info.status = READ_ERR_FORMAT;
            return info;
        }

        ch = fgetc(file);
        while (ch == ' ' || ch == '\t' || ch == '\r') {
            ch = fgetc(file);
        }
        if (ch != '\n' && ch != EOF) {
            fclose(file);
            info.status = READ_ERR_EXTRA_CHARS;
            return info;
        }

        if (t < 1 || t > N) {
            fclose(file);
            info.status = READ_ERR_TIME_RANGE;
            return info;
        }

        c = -1;
        for (i = 0; i < M; i++) {
            if (strcmp(comp, names[i]) == 0) {
                c = i;
                break;
            }
        }
        if (c < 0) {
            fclose(file);
            info.status = READ_ERR_COMPONENT;
            return info;
        }

        if (filled[c][t - 1]) {
            fclose(file);
            info.status = READ_ERR_DUPLICATE;
            return info;
        }

        filled[c][t - 1] = 1;
        series[c].x[t - 1] = x;
        total_records++;
    }

    fclose(file);
    info.total = total_records;

    if (total_records == 0) {
        info.status = READ_ERR_EMPTY;
        return info;
    }
    if (total_records != M * N) {
        info.status = READ_ERR_INCOMPLETE;
        return info;
    }

    return info;
}

//вычисляет производный показатель Q[i] = X[i] - X[i - k]
float compute_q(const Series *ptr_series, int index, int k) 
{
    if (ptr_series == NULL || k <= 0 || index - k < 0 || index >= N) {
        return 0.0f;
    }

    return ptr_series->x[index] - ptr_series->x[index - k]; //(*ptr_series).x[index])
}

//классифицирует состояние компонента по значению Q и порогу limit
int classify_state(float q, float limit) 
{
    if (q < -limit - EPS) {
        return STATE_DECREASE;
    } else if (q > limit + EPS) {
        return STATE_INCREASE;
    }
    return STATE_NORMAL;
}

//преобразует код состояния компонента в текстовое название
const char *state_name(int state) 
{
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

//определяет инциденты по правилу OR на отсчётах от K до N - 1
int check_incidents(const Series series[M], Incident *ptr_incidents, int max_incidents)
{
    int found, i, c, abnormal, first_component, first_type, st;
    float first_q, q;

    if (series == NULL || ptr_incidents == NULL || max_incidents <= 0) {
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
            ptr_incidents[found].time = i + 1;
            ptr_incidents[found].component = first_component;
            ptr_incidents[found].type = first_type;
            ptr_incidents[found].value = first_q;
            found++;
        }
    }

    return found;
}
