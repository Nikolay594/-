/*
 * Реализация модуля обработки телеметрии (вариант 17).
 * Функции модуля не выполняют консольный ввод-вывод:
 * диагностические сообщения печатает вызывающая функция main().
 */

#define _CRT_SECURE_NO_DEPRECATE

#include <stdio.h>
#include <string.h>
#include "telemetry.h"

/*
 * Назначение: считывает телеметрию из файла и проверяет корректность данных.
 * Параметры:
 *   filename - путь к входному файлу;
 *   series - массив структур телеметрии компонентов;
 *   times - массив номеров отсчётов времени;
 *   out_record_num - адрес переменной для номера проблемной записи (может быть NULL);
 *   out_total - адрес переменной для числа считанных записей (может быть NULL).
 * Возвращает: READ_OK (0) при успехе, иначе код ошибки READ_ERR_*.
 */
int read_series(const char *filename,
                Series series[M],
                int times[N],
                int *out_record_num,
                int *out_total) {
    FILE *file;
    const char *names[M] = { "API", "GPU", "WEB" };
    int filled[M][N] = { 0 };
    char comp[NAME_LEN];
    int total_records, record_num, c, i, t, ch;
    float x;

    if (out_record_num != NULL) {
        *out_record_num = 0;
    }
    if (out_total != NULL) {
        *out_total = 0;
    }

    if (filename == NULL || series == NULL || times == NULL) {
        return READ_ERR_ARGS;
    }

    file = fopen(filename, "r");
    if (file == NULL) {
        return READ_ERR_OPEN;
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

    while (record_num <= M * N && fscanf(file, "%15s", comp) == 1) {
        record_num++;
        if (out_record_num != NULL) {
            *out_record_num = record_num;
        }
        if (record_num > M * N) {
            fclose(file);
            if (out_total != NULL) {
                *out_total = total_records;
            }
            return READ_ERR_OVERFLOW;
        }

        if (fscanf(file, "%d %f", &t, &x) != 2) {
            fclose(file);
            return READ_ERR_FORMAT;
        }

        ch = fgetc(file);
        while (ch == ' ' || ch == '\t' || ch == '\r') {
            ch = fgetc(file);
        }
        if (ch != '\n' && ch != EOF) {
            fclose(file);
            return READ_ERR_EXTRA_CHARS;
        }

        if (t < 1 || t > N) {
            fclose(file);
            return READ_ERR_TIME_RANGE;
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
            return READ_ERR_COMPONENT;
        }

        if (filled[c][t - 1]) {
            fclose(file);
            return READ_ERR_DUPLICATE;
        }

        filled[c][t - 1] = 1;
        series[c].x[t - 1] = x;
        times[t - 1] = t;
        total_records++;
    }

    fclose(file);
    if (out_total != NULL) {
        *out_total = total_records;
    }

    if (total_records == 0) {
        return READ_ERR_EMPTY;
    }
    if (total_records != M * N) {
        return READ_ERR_INCOMPLETE;
    }

    return READ_OK;
}

/*
 * Назначение: вычисляет производный показатель Q[i] = X[i] - X[i - k].
 * Параметры:
 *   ptr_series - указатель на структуру компонента;
 *   index - индекс текущего отсчёта;
 *   k - период сравнения.
 * Возвращает: значение Q или 0.0f при некорректных параметрах.
 */
float compute_q(const Series *ptr_series, int index, int k) {
    if (ptr_series == NULL || k <= 0 || index - k < 0 || index >= N) {
        return 0.0f;
    }

    return ptr_series->x[index] - ptr_series->x[index - k];
}

/*
 * Назначение: классифицирует состояние компонента по значению Q и порогу limit.
 * Параметры:
 *   q - значение производного показателя;
 *   limit - пороговое значение L.
 * Возвращает: STATE_DECREASE, STATE_NORMAL или STATE_INCREASE.
 */
int classify_state(float q, float limit) {
    if (q < -limit - EPS) {
        return STATE_DECREASE;
    } else if (q > limit + EPS) {
        return STATE_INCREASE;
    }
    return STATE_NORMAL;
}

/*
 * Назначение: преобразует код состояния компонента в текстовое название.
 * Параметры:
 *   state - код состояния (STATE_DECREASE, STATE_NORMAL, STATE_INCREASE).
 * Возвращает: указатель на строку с названием состояния.
 */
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

/*
 * Назначение: определяет инциденты по правилу OR на отсчётах от K до N - 1.
 * Параметры:
 *   series - массив структур телеметрии компонентов;
 *   times - массив номеров отсчётов времени;
 *   ptr_incidents - массив для записи найденных инцидентов;
 *   max_incidents - максимальное число сохраняемых инцидентов.
 * Возвращает: количество зафиксированных инцидентов.
 */
int check_incidents(const Series series[M],
                    const int times[N],
                    Incident *ptr_incidents,
                    int max_incidents) {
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
