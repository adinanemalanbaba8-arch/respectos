#include <stdint.h>

static uint8_t inb(uint16_t port)
{
    uint8_t value;

    __asm__ volatile ("inb %1, %0" : "=a" (value) : "Nd" (port));
    return value;
}

static void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" :: "a" (value), "Nd" (port));
}

#define COLS 80
#define ROWS 25

static volatile uint16_t *screen = (uint16_t *)0xB8000;
static int row, col;
static uint8_t color = 0x0F;

static void set_color(uint8_t fg, uint8_t bg)
{
    color = (uint8_t)(fg | bg << 4);
}

static void move_cursor(void)
{
    int pos = row * COLS + col;

    outb(0x3D4, 15);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 14);
    outb(0x3D5, (uint8_t)(pos >> 8));
}

static void clear(void)
{
    for (int i = 0; i < COLS * ROWS; i++)
        screen[i] = ' ' | (uint16_t)color << 8;
    row = col = 0;
    move_cursor();
}

static void putc(char c)
{
    if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\b' && col > 0) {
        col--;
        screen[row * COLS + col] = ' ' | (uint16_t)color << 8;
    } else {
        screen[row * COLS + col] = c | (uint16_t)color << 8;
        if (++col == COLS) {
            col = 0;
            row++;
        }
    }
    if (row == ROWS) {
        for (int i = 0; i < (ROWS - 1) * COLS; i++)
            screen[i] = screen[i + COLS];
        for (int i = (ROWS - 1) * COLS; i < ROWS * COLS; i++)
            screen[i] = ' ' | (uint16_t)color << 8;
        row = ROWS - 1;
    }
    move_cursor();
}

static void puts(const char *s)
{
    while (*s)
        putc(*s++);
}

static void putdec(unsigned int v)
{
    char digits[10];
    int n = 0;

    do {
        digits[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0);
    while (n > 0)
        putc(digits[--n]);
}

static const char key_map[128] = {
    0,    0x1B, '1',  '2',  '3',  '4',  '5',  '6',
    '7',  '8',  '9',  '0',  '-',  '=',  '\b', '\t',
    'q',  'w',  'e',  'r',  't',  'y',  'u',  'i',
    'o',  'p',  '[',  ']',  '\n', 0,    'a',  's',
    'd',  'f',  'g',  'h',  'j',  'k',  'l',  ';',
    '\'', '`',  0,    '\\', 'z',  'x',  'c',  'v',
    'b',  'n',  'm',  ',',  '.',  '/',  0,    '*',
    0,    ' ',  0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    '7',
    '8',  '9',  '-',  '4',  '5',  '6',  '+',  '1',
    '2',  '3',  '0',  '.',
};

static const char shift_map[128] = {
    0,    0x1B, '!',  '@',  '#',  '$',  '%',  '^',
    '&',  '*',  '(',  ')',  '_',  '+',  '\b', '\t',
    'Q',  'W',  'E',  'R',  'T',  'Y',  'U',  'I',
    'O',  'P',  '{',  '}',  '\n', 0,    'A',  'S',
    'D',  'F',  'G',  'H',  'J',  'K',  'L',  ':',
    '"',  '~',  0,    '|',  'Z',  'X',  'C',  'V',
    'B',  'N',  'M',  '<',  '>',  '?',  0,    '*',
    0,    ' ',  0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    '7',
    '8',  '9',  '-',  '4',  '5',  '6',  '+',  '1',
    '2',  '3',  '0',  '.',
};

static int shift_down;

static char getkey(void)
{
    for (;;) {
        uint8_t code;

        while (!(inb(0x64) & 1))
            ;
        code = inb(0x60);
        if (code == 0xE0) {
            while (!(inb(0x64) & 1))
                ;
            inb(0x60);
            continue;
        }
        if (code & 0x80) {
            if (code == 0xAA || code == 0xB6)
                shift_down = 0;
            continue;
        }
        if (code == 0x2A || code == 0x36) {
            shift_down = 1;
            continue;
        }
        if (code < 128) {
            char c = shift_down ? shift_map[code] : key_map[code];

            if (c)
                return c;
        }
    }
}

static void readline(char *buf, int maxlen)
{
    int len = 0;

    for (;;) {
        char c = getkey();

        if (c == '\n') {
            puts("\n");
            buf[len] = '\0';
            return;
        }
        if (c == '\b') {
            if (len > 0) {
                len--;
                putc('\b');
            }
        } else if (len < maxlen - 1 && c >= ' ') {
            buf[len++] = c;
            putc(c);
        }
    }
}

#define VERSION "RespectOS 0.0.1"

#define MEM_KIB (*(volatile uint32_t *)0x7E00)

static int streq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int starts(const char *s, const char *prefix)
{
    while (*prefix)
        if (*s++ != *prefix++)
            return 0;
    return 1;
}

/* Разбирает десятичное число и сдвигает указатель за него.
   Возвращает 0, если цифр нет или число слишком большое. */
static int parse_num(const char **s, unsigned int *out)
{
    const char *p = *s;
    unsigned int v = 0;

    if (*p < '0' || *p > '9')
        return 0;
    while (*p >= '0' && *p <= '9') {
        unsigned int d = (unsigned int)(*p - '0');

        if (v > (0xFFFFFFFFu - d) / 10) /* защита от переполнения */
            return 0;
        v = v * 10 + d;
        p++;
    }
    *s = p;
    *out = v;
    return 1;
}

static void run_command(const char *line)
{
    if (streq(line, "help")) {
        puts("commands: help, clear, echo <text>, info, color <n>, add <a> <b>, reboot, halt\n");
    } else if (streq(line, "clear")) {
        clear();
    } else if (starts(line, "echo ")) {
        puts(line + 5);
        puts("\n");
    } else if (streq(line, "info")) {
        puts(VERSION "\nkernel: 0x10000, stack: 0x90000\n");
        puts("extended memory: ");
        putdec(MEM_KIB);
        puts(" KiB\n");
    } else if (streq(line, "reboot")) {
        outb(0x64, 0xFE);
        for (;;)
            ;
    } else if (streq(line, "halt")) {
        puts("System halted. Vsyo! Mozhno zakryt QEMU.\n");
        for (;;)
            __asm__ volatile ("cli; hlt");
    } else if (starts(line, "color ")) {
        const char *p = line + 6;   /* пропускаем "color " */
        unsigned int n;

        if (parse_num(&p, &n) && *p == '\0' && n <= 15) {
            set_color((uint8_t)n, 0);
            puts("color changed\n");
        } else {
            puts("error: usage color <0-15>\n");
        }
    } else if (starts(line, "add ")) {
        const char *p = line + 4;   /* пропускаем "add " */
        unsigned int a, b;

        if (parse_num(&p, &a) && *p++ == ' ' && parse_num(&p, &b) &&
            *p == '\0' && a <= 0xFFFFFFFFu - b) {
            putdec(a + b);
            puts("\n");
        } else {
            puts("error: usage add <a> <b>\n");
        }
    } else if (line[0]) {
        puts("unknown command, disrespect: ");
        puts(line);
        puts(" (type 'help')\n");
    }
}

void kmain(void)
{
    char line[128];

    set_color(0x0F, 0);
    clear();
    puts("Welcome to " VERSION ", kollega!\n");
    puts("Type 'help' to list commands. RESPECT!\n\n");
    for (;;) {
        puts("> ");
        readline(line, sizeof line);
        run_command(line);
    }
}
