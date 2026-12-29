#define _CRT_SECURE_NO_DEPRECATE

#include <locale.h>
#include <stdio.h>
#include "telemetry.h"

int main(void) {
    Series series[M];           // телеметрия компонентов
    Incident incidents[M * N];  // список зафиксированных инцидентов
    ReadInfo info;
    int inc_count, c, i, st;
    float q;

    setlocale(LC_CTYPE, "RUS");

    printf("Программа контроля облачной инфраструктуры.\n");
    printf("Назначение: анализ телеметрии компонентов API, GPU, WEB из файла %s.\n\n", DATA_FILE);

    info = read_series(DATA_FILE, series);
    if (info.status != READ_OK) {
        switch (info.status) {
        case READ_ERR_ARGS:
            printf("Ошибка: переданы некорректные параметры функции чтения.\n");
            break;
        case READ_ERR_OPEN:
            printf("Ошибка: не удалось открыть файл %s.\n", DATA_FILE);
            break;
        case READ_ERR_FORMAT:
            printf("Ошибка в записи %d: неверный формат (<компонент> <T> <X>).\n", info.record_num);
            break;
        case READ_ERR_EXTRA_CHARS:
            printf("Ошибка в записи %d: лишние символы в строке.\n", info.record_num);
            break;
        case READ_ERR_TIME_RANGE:
            printf("Ошибка в записи %d: время T вне диапазона 1..%d.\n", info.record_num, N);
            break;
        case READ_ERR_COMPONENT:
            printf("Ошибка в записи %d: неизвестный код компонента.\n", info.record_num);
            break;
        case READ_ERR_DUPLICATE:
            printf("Ошибка в записи %d: дублирующая запись (компонент, T).\n", info.record_num);
            break;
        case READ_ERR_EMPTY:
            printf("Ошибка: файл %s пуст.\n", DATA_FILE);
            break;
        case READ_ERR_INCOMPLETE:
            printf("Ошибка: ожидалось %d записей, получено %d.\n", M * N, info.total);
            break;
        case READ_ERR_OVERFLOW:
            printf("Ошибка: записей в файле больше допустимого (%d).\n", M * N);
            break;
        default:
            printf("Ошибка чтения данных из файла %s (код %d).\n", DATA_FILE, info.status);
            break;
        }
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
                   i + 1, series[c].x[i], series[c].x[i - K], q, state_name(st));
        }
        printf("\n");
    }

    inc_count = check_incidents(series, incidents, M * N);
    printf("Зафиксировано инцидентов (временных точек с отклонением хотя бы у одного компонента): %d\n", inc_count);

    for (i = 0; i < inc_count; i++) {
        printf("  t=%d: компонент %s, Q=%.2f, состояние %s\n",
               incidents[i].time, series[incidents[i].component].name,
               incidents[i].value, state_name(incidents[i].type));
    }

    return 0;
}
