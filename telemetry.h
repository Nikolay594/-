/*
 * Заголовочный файл модуля обработки телеметрии (вариант 17).
 * Содержит константы, коды ошибок, структуры и прототипы функций.
 */

#ifndef TELEMETRY_H
#define TELEMETRY_H

#define N 5                     /* количество отсчётов времени */
#define M 3                     /* количество компонентов */
#define K 2                     /* период сравнения */
#define L 1.0f                  /* порог классификации состояния */
#define EPS 1e-6f               /* погрешность сравнения float */
#define NAME_LEN 16             /* размер буфера имени компонента */
#define DATA_FILE "telemetry.txt"

#define STATE_DECREASE -1       /* состояние: снижение */
#define STATE_NORMAL 0          /* состояние: норма */
#define STATE_INCREASE 1        /* состояние: рост */

#define READ_OK 0               /* чтение выполнено успешно */
#define READ_ERR_ARGS 1         /* некорректные аргументы (NULL) */
#define READ_ERR_OPEN 2         /* не удалось открыть файл */
#define READ_ERR_FORMAT 3       /* неверный формат записи */
#define READ_ERR_EXTRA_CHARS 4  /* лишние символы в строке */
#define READ_ERR_TIME_RANGE 5   /* время T вне диапазона 1..N */
#define READ_ERR_COMPONENT 6    /* неизвестный код компонента */
#define READ_ERR_DUPLICATE 7    /* дублирующая запись (компонент, T) */
#define READ_ERR_EMPTY 8        /* файл пуст */
#define READ_ERR_INCOMPLETE 9   /* получено меньше M * N записей */
#define READ_ERR_OVERFLOW 10    /* записей больше, чем M * N */

typedef struct {
    char name[NAME_LEN];        /* код компонента */
    float x[N];                 /* массив значений метрики */
} Series;

typedef struct {
    int time;                   /* номер отсчёта */
    int component;              /* индекс компонента с отклонением */
    int type;                   /* код состояния компонента */
    float value;                /* значение показателя Q */
} Incident;

int read_series(const char *filename,
                Series series[M],
                int times[N],
                int *out_record_num,
                int *out_total);

float compute_q(const Series *ptr_series, int index, int k);
int classify_state(float q, float limit);
const char *state_name(int state);
int check_incidents(const Series series[M],
                    const int times[N],
                    Incident *ptr_incidents,
                    int max_incidents);

#endif
