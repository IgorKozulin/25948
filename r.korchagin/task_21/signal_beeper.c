#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <sys/time.h>

/*
 * Режимы работы:
 *   ./signal_beeper               обычная пищалка (задание 21)
 *   ./signal_beeper -march        по Ctrl+C играет ритм "Имперского марша"
 *   ./signal_beeper -morse [текст] программа САМА:
 *                                   1) переводит текст (по умолчанию "SOS") в точки и тире
 *                                      и создает файл morse.txt;
 *                                   2) читает этот файл и посылает себе сигналы:
 *                                      '.' -> SIGINT  (1 звонок), '-' -> SIGTSTP (2 звонка),
 *                                      ' ' -> SIGUSR1 (конец буквы), '/' -> SIGUSR2 (конец слова);
 *                                      любой другой символ в файле пропускается;
 *                                   3) в конце посылает себе SIGQUIT, расшифровывает принятое
 *                                      и печатает текст и число сигналов.
 *   ./signal_beeper -play файл    то же, но файл с точками и тире уже готов (шаг 1 пропускается)
 *   ./signal_beeper -decode файл  только расшифровать файл (без звука и сигналов)
 */

// Счетчик прозвучавших сигналов.
// volatile — компилятор не кэширует значение в регистре,
// sig_atomic_t — чтение/запись выполняются атомарно (безопасно для обработчиков).
volatile sig_atomic_t bell_counter = 0;

static int march_mode = 0;
volatile sig_atomic_t pending = 0;   // фразы марша, ожидающие проигрывания

// ----- состояние режима Морзе -----
static char morse_buf[2048];                 // накопленные точки/тире
volatile sig_atomic_t morse_len = 0;
volatile sig_atomic_t quit_flag = 0;

// Таблица Морзе (латиница, цифры, несколько знаков)
typedef struct { char ch; const char *code; } MorseEntry;
static const MorseEntry MORSE_TABLE[] = {
    {'A',".-"},{'B',"-..."},{'C',"-.-."},{'D',"-.."},{'E',"."},{'F',"..-."},
    {'G',"--."},{'H',"...."},{'I',".."},{'J',".---"},{'K',"-.-"},{'L',".-.."},
    {'M',"--"},{'N',"-."},{'O',"---"},{'P',".--."},{'Q',"--.-"},{'R',".-."},
    {'S',"..."},{'T',"-"},{'U',"..-"},{'V',"...-"},{'W',".--"},{'X',"-..-"},
    {'Y',"-.--"},{'Z',"--.."},
    {'0',"-----"},{'1',".----"},{'2',"..---"},{'3',"...--"},{'4',"....-"},
    {'5',"....."},{'6',"-...."},{'7',"--..."},{'8',"---.."},{'9',"----."},
    {'.',".-.-.-"},{',',"--..--"},{'?',"..--.."},{'!',"-.-.--"},
    {0,NULL}
};

// ================= Обычный режим и марш =================

// Обработчик SIGINT (Ctrl+C)
void on_interrupt(int signo) {
    (void)signo;
    if (march_mode)
        pending++;                       // играть будет основной цикл
    else
        write(STDOUT_FILENO, "\a", 1);   // обычный режим: один звонок
    bell_counter++;
}

// Обработчик SIGQUIT (Ctrl+\): итог и завершение
void on_quit(int signo) {
    (void)signo;
    char msg[128];

    int len = snprintf(msg, sizeof(msg),
             "\nВсего прозвучало сигналов: %d\nПрограмма завершена по SIGQUIT\n",
             (int)bell_counter);

    write(STDOUT_FILENO, msg, len);

    // _exit, а не exit: не трогаем буферы stdio внутри обработчика
    _exit(EXIT_SUCCESS);
}

// Спит ms миллисекунд, даже если usleep прервали сигналом.
// Используем gettimeofday/usleep: они есть в libc и на Solaris не требуют -lrt.
static void sleep_ms(long ms) {
    struct timeval now, end;
    gettimeofday(&end, NULL);
    end.tv_sec += ms / 1000;
    end.tv_usec += (ms % 1000) * 1000;
    if (end.tv_usec >= 1000000) {
        end.tv_sec++;
        end.tv_usec -= 1000000;
    }

    for (;;) {
        gettimeofday(&now, NULL);
        long left_us = (end.tv_sec - now.tv_sec) * 1000000L
                     + (end.tv_usec - now.tv_usec);
        if (left_us <= 0) break;
        usleep((useconds_t)left_us);   // прервали сигналом — цикл досыпает
    }
}

// Ритм начала "Imperial March". Значение — пауза (мс) после очередного звонка.
static void play_march(void) {
    static const long gap_ms[] = {450, 450, 450, 340, 110, 450, 340, 110, 0};
    size_t n = sizeof(gap_ms) / sizeof(gap_ms[0]);

    for (size_t i = 0; i < n; i++) {
        write(STDOUT_FILENO, "\a", 1);
        sleep_ms(gap_ms[i]);
    }
}

// ================= Азбука Морзе =================

static void morse_append(char c) {
    if (morse_len < (int)sizeof(morse_buf) - 3)
        morse_buf[morse_len++] = c;
}

// Точка: SIGINT
void on_dot(int signo) {
    (void)signo;
    write(STDOUT_FILENO, "\a", 1);
    morse_append('.');
    bell_counter++;
}

// Тире: SIGTSTP
void on_dash(int signo) {
    (void)signo;
    write(STDOUT_FILENO, "\a\a", 2);
    morse_append('-');
    bell_counter++;
}

// Конец буквы: SIGUSR1 (в файле это пробел)
void on_letter_gap(int signo) {
    (void)signo;
    morse_append(' ');
}

// Конец слова: SIGUSR2 (в файле это '/')
void on_word_gap(int signo) {
    (void)signo;
    morse_append('/');
}

// SIGQUIT в режиме Морзе: только поднимаем флаг, всю работу делает main
void on_quit_flag(int signo) {
    (void)signo;
    quit_flag = 1;
}

// Расшифровывает текст из точек, тире и '/'. Токены, где есть что-то другое,
// и неизвестные коды заменяются на '?'. Возвращает число нераспознанных токенов.
static int decode_morse(const char *src, char *out, size_t outsz) {
    char tok[32];
    size_t tl = 0, ol = 0;
    int bad = 0, unknown = 0;

    for (size_t i = 0;; i++) {
        char c = src[i];
        int end = (c == '\0');
        int ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');

        if (end || ws) {
            if (tl > 0 || bad) {
                tok[tl] = '\0';
                char ch = 0;
                if (!bad && strcmp(tok, "/") == 0) {
                    ch = ' ';
                } else if (!bad) {
                    for (const MorseEntry *e = MORSE_TABLE; e->code; e++)
                        if (strcmp(e->code, tok) == 0) { ch = e->ch; break; }
                }
                if (!ch) { ch = '?'; unknown++; }
                if (ol < outsz - 1) out[ol++] = ch;
            }
            tl = 0; bad = 0;
            if (c == '\n' && ol < outsz - 1) out[ol++] = '\n';
            if (end) break;
        } else if (c == '.' || c == '-' || c == '/') {
            if (tl < sizeof(tok) - 1) tok[tl++] = c; else bad = 1;
        } else {
            bad = 1;          // не точка и не тире
            if (tl < sizeof(tok) - 1) tok[tl++] = c;
        }
    }
    // убираем пробелы в конце
    while (ol > 0 && out[ol - 1] == ' ') ol--;
    out[ol] = '\0';
    return unknown;
}

// Режим -decode: читает файл и печатает расшифровку
static int decode_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return EXIT_FAILURE; }

    char data[4096], text[4096];
    size_t n = fread(data, 1, sizeof(data) - 1, f);
    fclose(f);
    data[n] = '\0';

    int unknown = decode_morse(data, text, sizeof(text));
    printf("%s\n", text);
    if (unknown) fprintf(stderr, "Нераспознано токенов: %d\n", unknown);
    return EXIT_SUCCESS;
}

// Текст -> Морзе: буквы через пробел, слова через " / ".
// Регистр не важен, символы вне таблицы пропускаются (их число в *skipped).
static void encode_morse(const char *text, char *out, size_t outsz, int *skipped) {
    size_t ol = 0;
    int first = 1, pending_sep = 0;

    for (const char *p = text; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { pending_sep = 1; continue; }
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 'a' + 'A');

        const char *code = NULL;
        for (const MorseEntry *e = MORSE_TABLE; e->code; e++)
            if ((unsigned char)e->ch == c) { code = e->code; break; }
        if (!code) { (*skipped)++; continue; }

        size_t need = strlen(code) + 4;
        if (ol + need >= outsz) break;
        if (!first && pending_sep) { out[ol++] = ' '; out[ol++] = '/'; }
        if (!first) out[ol++] = ' ';
        memcpy(out + ol, code, strlen(code));
        ol += strlen(code);
        first = 0;
        pending_sep = 0;
    }
    out[ol] = '\0';
}

// Режимы -morse / -play: читает файл с точками и тире и посылает себе сигналы
static int play_file(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) { perror(path); return EXIT_FAILURE; }

    char data[4096];
    size_t n = fread(data, 1, sizeof(data) - 1, f);
    fclose(f);
    data[n] = '\0';

    // Обработчики. sa_mask заполнена: обработчики не прерывают друг друга.
    struct sigaction act;
    memset(&act, 0, sizeof(act));
    sigfillset(&act.sa_mask);
    act.sa_flags = SA_RESTART;

    act.sa_handler = on_dot;        sigaction(SIGINT,  &act, NULL);
    act.sa_handler = on_dash;       sigaction(SIGTSTP, &act, NULL);
    act.sa_handler = on_letter_gap; sigaction(SIGUSR1, &act, NULL);
    act.sa_handler = on_word_gap;   sigaction(SIGUSR2, &act, NULL);
    act.sa_handler = on_quit_flag;  sigaction(SIGQUIT, &act, NULL);

    printf("Читаю %s и передаю его сигналами самому себе...\n", path);
    printf("(. -> SIGINT, - -> SIGTSTP, пробел -> SIGUSR1, / -> SIGUSR2)\n");
    fflush(stdout);

    pid_t me = getpid();
    int skipped = 0;

    for (size_t i = 0; i < n; i++) {
        char c = data[i];
        if (c == '.')      kill(me, SIGINT);
        else if (c == '-') kill(me, SIGTSTP);
        else if (c == ' ') kill(me, SIGUSR1);
        else if (c == '/') kill(me, SIGUSR2);
        else if (c == '\n' || c == '\r' || c == '\t') continue;
        else { skipped++; continue; }   // не точка и не тире — пропускаем

        // Пауза, чтобы звонки были слышны отдельно
        sleep_ms(c == '/' ? 500 : (c == ' ' ? 300 : 220));
    }

    // Конец передачи — по условию задания завершаемся по SIGQUIT
    kill(me, SIGQUIT);
    while (!quit_flag)
        pause();

    morse_buf[morse_len] = '\0';
    int end = morse_len;
    while (end > 0 && (morse_buf[end - 1] == ' ' || morse_buf[end - 1] == '/'))
        end--;
    morse_buf[end] = '\0';

    char text[2048];
    int unknown = decode_morse(morse_buf, text, sizeof(text));

    printf("\nВсего прозвучало сигналов: %d\n", (int)bell_counter);
    printf("Принято: %s\n", morse_buf);
    printf("Расшифровка: %s\n", text);
    if (skipped) printf("Пропущено символов, не являющихся точкой или тире: %d\n", skipped);
    if (unknown) printf("Нераспознанных кодов: %d (показаны как '?')\n", unknown);
    printf("Программа завершена по SIGQUIT\n");
    return EXIT_SUCCESS;
}

// Режим -morse: создает файл из текста, затем проигрывает его
static int run_morse(const char *text, const char *file_name) {
    char morse[2048];
    int skipped = 0;
    encode_morse(text, morse, sizeof(morse), &skipped);

    FILE *f = fopen(file_name, "w");
    if (!f) { perror(file_name); return EXIT_FAILURE; }
    fprintf(f, "%s\n", morse);
    fclose(f);

    printf("Текст: %s\n", text);
    printf("Создан файл %s: %s\n", file_name, morse);
    if (skipped) printf("(символов, которых нет в таблице, пропущено: %d)\n", skipped);
    fflush(stdout);

    return play_file(file_name);
}

int main(int argc, char *argv[]) {
    struct sigaction act_int, act_quit;

    if (argc > 1 && strcmp(argv[1], "-morse") == 0) {
        // Все аргументы после -morse склеиваются в один текст
        char text[512] = "";
        for (int i = 2; i < argc; i++) {
            if (i > 2) strncat(text, " ", sizeof(text) - strlen(text) - 1);
            strncat(text, argv[i], sizeof(text) - strlen(text) - 1);
        }
        return run_morse(argc > 2 ? text : "SOS", "morse.txt");
    }

    if (argc > 2 && strcmp(argv[1], "-play") == 0)
        return play_file(argv[2]);

    if (argc > 2 && strcmp(argv[1], "-decode") == 0)
        return decode_file(argv[2]);

    if (argc > 1 && strcmp(argv[1], "-march") == 0)
        march_mode = 1;

    act_int.sa_handler = on_interrupt;
    sigemptyset(&act_int.sa_mask);
    act_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &act_int, NULL);

    act_quit.sa_handler = on_quit;
    sigemptyset(&act_quit.sa_mask);
    act_quit.sa_flags = 0;
    sigaction(SIGQUIT, &act_quit, NULL);

    printf("Пищалка запущена!\n");
    if (march_mode)
        printf("Нажмите Ctrl+C — прозвучит ритм Имперского марша\n");
    else
        printf("Нажмите Ctrl+C — будет звуковой сигнал\n");
    printf("Нажмите Ctrl+\\ — программа завершится с подсчетом сигналов\n");
    printf("Ожидаю сигналов...\n");
    fflush(stdout);

    if (!march_mode) {
        // pause() усыпляет процесс до прихода любого сигнала
        for (;;) {
            pause();
        }
    }

    // Режим марша: SIGINT блокируем, пока читаем/уменьшаем pending;
    // sigsuspend атомарно разблокирует сигнал на время ожидания.
    sigset_t int_set, old_mask;
    sigemptyset(&int_set);
    sigaddset(&int_set, SIGINT);
    sigprocmask(SIG_BLOCK, &int_set, &old_mask);

    for (;;) {
        while (pending == 0)
            sigsuspend(&old_mask);
        pending--;

        sigprocmask(SIG_SETMASK, &old_mask, NULL);  // во время игры SIGINT доступен
        play_march();
        sigprocmask(SIG_BLOCK, &int_set, NULL);
    }

    return 0;
}

