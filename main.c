#define F_CPU 8000000UL
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <avr/pgmspace.h>

/*=============================================================
 *  HANG SO & GIOI HAN
 *=============================================================*/
#define MAX          64
#define HISTORY_MAX  10
#define STACK_SIZE   24
#define AUTO_OFF_SEC 180

/*=============================================================
 *  LCD CONFIG
 *=============================================================*/
#define LCD_CTRL_PORT   PORTD
#define LCD_CTRL_DDR    DDRD
#define LCD_RS          PD0
#define LCD_RW          PD1
#define LCD_EN          PD2

#define LCD_DATA_PORT   PORTA
#define LCD_DATA_DDR    DDRA
#define LCD_D4          PA4
#define LCD_D5          PA5
#define LCD_D6          PA6
#define LCD_D7          PA7

#define LCD_COLS        16
#define LCD_ROWS        2

/*=============================================================
 *  LCD PROTOTYPES
 *=============================================================*/
void lcd_init(void);
void lcd_cmd(uint8_t cmd);
void lcd_data(uint8_t data);
void lcd_clear(void);
void lcd_gotoxy(uint8_t col, uint8_t row);
void lcd_print_string(const char *str);
void lcd_print_number(long num);

/*=============================================================
 *  LCD STATIC FUNCTIONS
 *=============================================================*/
static void lcd_pulse_enable(void)
{
    LCD_CTRL_PORT |= (1 << LCD_EN);
    _delay_us(1);
    LCD_CTRL_PORT &= ~(1 << LCD_EN);
    _delay_us(1);
}

static void lcd_send_nibble(uint8_t nibble)
{
    LCD_DATA_PORT &= ~((1<<LCD_D4)|(1<<LCD_D5)|(1<<LCD_D6)|(1<<LCD_D7));
    if (nibble & 0x10) LCD_DATA_PORT |= (1 << LCD_D4);
    if (nibble & 0x20) LCD_DATA_PORT |= (1 << LCD_D5);
    if (nibble & 0x40) LCD_DATA_PORT |= (1 << LCD_D6);
    if (nibble & 0x80) LCD_DATA_PORT |= (1 << LCD_D7);
    lcd_pulse_enable();
}

static void lcd_send_byte(uint8_t byte, uint8_t rs)
{
    LCD_CTRL_PORT &= ~(1 << LCD_RW);
    if (rs) LCD_CTRL_PORT |= (1 << LCD_RS);
    else    LCD_CTRL_PORT &= ~(1 << LCD_RS);
    lcd_send_nibble(byte & 0xF0);
    lcd_send_nibble((byte << 4) & 0xF0);
    _delay_us(50);
}

/*=============================================================
 *  LCD PUBLIC FUNCTIONS
 *=============================================================*/
void lcd_init(void)
{
    LCD_CTRL_DDR |= (1<<LCD_RS)|(1<<LCD_RW)|(1<<LCD_EN);
    LCD_DATA_DDR |= (1<<LCD_D4)|(1<<LCD_D5)|(1<<LCD_D6)|(1<<LCD_D7);
    LCD_CTRL_PORT &= ~((1<<LCD_RS)|(1<<LCD_RW)|(1<<LCD_EN));
    LCD_DATA_PORT &= ~((1<<LCD_D4)|(1<<LCD_D5)|(1<<LCD_D6)|(1<<LCD_D7));
    _delay_ms(20);
    lcd_send_nibble(0x30); _delay_ms(5);
    lcd_send_nibble(0x30); _delay_us(150);
    lcd_send_nibble(0x30); _delay_us(150);
    lcd_send_nibble(0x20); _delay_us(150);
    lcd_cmd(0x28);
    lcd_cmd(0x08);
    lcd_cmd(0x01); _delay_ms(2);
    lcd_cmd(0x06);
    lcd_cmd(0x0C);
}

void lcd_cmd(uint8_t cmd)
{
    lcd_send_byte(cmd, 0);
    if (cmd == 0x01 || cmd == 0x02) _delay_ms(2);
}

void lcd_data(uint8_t data) { lcd_send_byte(data, 1); }

void lcd_clear(void) { lcd_cmd(0x01); _delay_ms(2); }

void lcd_gotoxy(uint8_t col, uint8_t row)
{
    uint8_t row_offsets[] = {0x00, 0x40};
    if (row >= LCD_ROWS) row = LCD_ROWS - 1;
    if (col >= LCD_COLS) col = LCD_COLS - 1;
    lcd_cmd(0x80 | (col + row_offsets[row]));
}

void lcd_print_string(const char *str)
{
    uint8_t col = 0, row = 0;
    while (*str && row < LCD_ROWS) {
        if (col >= LCD_COLS) {
            row++; col = 0;
            if (row < LCD_ROWS) lcd_gotoxy(0, row);
            else break;
        }
        lcd_data((uint8_t)(*str));
        str++; col++;
    }
}

void lcd_print_number(long num)
{
    char buf[12];
    snprintf(buf, sizeof(buf), "%ld", num);
    lcd_print_string(buf);
}

/*=============================================================
 *  BAN DO PHIM KEYPAD 8x5
 *  - '\b' = DEL (xoa tung ky tu)
 *  - '!'  = CLR (xoa het)
 *  - ','  = dau phay cho ham 2 tham so
 *=============================================================*/
const char PROGMEM keymap[8][5] = {
    {'p', 'o', '\b', '!', 'a'},   /* PWR, OPT, DEL, CLR, Ans */
    {'U', 'V', 'L',  'R', 'h'},   /* UP, DOWN, LEFT, RIGHT, log */
    {'s', 'c', 't',  'q', 'l'},   /* sin, cos, tan, sqrt, ln */
    {'i', 'e', '(',  ')', '^'},   /* pi, e, (, ), ^ */
    {'7', '8', '9',  '*', '/'},
    {'4', '5', '6',  '+', '-'},
    {'1', '2', '3',  'd', '='},   /* d khong dung */
    {'0', ',', '.',  ' ', ' '}    /* 0, comma, dot */
};

/*=============================================================
 *  KEYPAD 8x5
 *=============================================================*/
void keypad_init(void) {
    MCUCR |= (1<<JTD); MCUCR |= (1<<JTD);
    DDRC  =  0xFF; PORTC =  0xFF;
    DDRB  &= ~0x1F; PORTB |=  0x1F;
}

char keypad_scan(void) {
    for (uint8_t r = 0; r < 8; r++) {
        PORTC = (uint8_t)(~(1 << r));
        _delay_us(10);
        uint8_t col = PINB & 0x1F;
        if (col != 0x1F) {
            _delay_ms(20);
            if ((PINB & 0x1F) == col) {
                for (uint8_t c = 0; c < 5; c++) {
                    if (!(col & (1 << c))) {
                        while (!(PINB & (1 << c)));
                        _delay_ms(10);
                        return pgm_read_byte(&keymap[r][c]);
                    }
                }
            }
        }
    }
    return 0;
}

/*=============================================================
 *  TIMER1 - CTC, ngat moi 10ms
 *=============================================================*/
volatile uint16_t g_idle_10ms  = 0;
volatile uint8_t  g_blink_cnt  = 0;
volatile uint8_t  g_blink_st   = 1;
volatile uint8_t  g_blink_flag = 0;
volatile uint8_t  g_autooff    = 0;

void timer1_init(void) {
    TCCR1B = (1<<WGM12)|(1<<CS11)|(1<<CS10);
    OCR1A  = 1249;
    TIMSK1 = (1<<OCIE1A);
}

ISR(TIMER1_COMPA_vect) {
    g_idle_10ms++;
    if (g_idle_10ms >= (uint16_t)(AUTO_OFF_SEC * 100U)) {
        g_idle_10ms = 0; g_autooff = 1;
    }
    g_blink_cnt++;
    if (g_blink_cnt >= 50) {
        g_blink_cnt = 0; g_blink_st = !g_blink_st; g_blink_flag = 1;
    }
}

static inline void reset_idle(void) { cli(); g_idle_10ms = 0; sei(); }

/*=============================================================
 *  BIEN TOAN CUC
 *=============================================================*/
char     s[MAX]       = "";
uint8_t  cur          = 0;
float    ans          = 0.0f;
uint8_t  deg_mode     = 1;
uint8_t  pwr          = 0;
uint8_t  opt_menu     = 0;
uint8_t  has_result   = 0;
float    result       = 0.0f;
uint8_t  has_error    = 0;

char     hist[HISTORY_MAX][MAX];
uint8_t  hist_cnt  = 0;
int8_t   hist_pos  = -1;

/*=============================================================
 *  FLOAT_TO_STR
 *=============================================================*/
static void float_to_str(float val, char *buf) {
    if (fabsf(val) < 5e-7f) { strcpy(buf, "0"); return; }
    dtostrf(val, 1, 4, buf);
    char *dot = strchr(buf, '.');
    if (dot) {
        char *end = buf + strlen(buf) - 1;
        while (end > dot && *end == '0') *end-- = '\0';
        if (*end == '.') *end = '\0';
    }
}

/*=============================================================
 *  HIEN THI LCD VOI CON TRO NHAP NHAY
 *=============================================================*/
static void lcd_display_with_cursor(void) {
    char display_line[LCD_COLS + 1];
    char mode_str[6];
    uint8_t prefix_len;

    if (deg_mode) strcpy(mode_str, "[DEG]");
    else          strcpy(mode_str, "[RAD]");
    prefix_len = strlen(mode_str);

    uint8_t expr_len  = strlen(s);
    uint8_t show_start = 0;
    if (expr_len + prefix_len + 1 > LCD_COLS)
        show_start = expr_len + prefix_len + 1 - LCD_COLS;
    if (show_start > expr_len) show_start = expr_len;

    uint8_t pos = 0;
    for (uint8_t i = 0; i < prefix_len && pos < LCD_COLS; i++)
        display_line[pos++] = mode_str[i];
    if (pos < LCD_COLS) display_line[pos++] = ' ';

    for (uint8_t i = show_start; i < expr_len && pos < LCD_COLS - 1; i++) {
        if (i == cur && g_blink_st) display_line[pos++] = '|';
        display_line[pos++] = s[i];
    }
    if (cur == expr_len && g_blink_st && pos < LCD_COLS)
        display_line[pos++] = '|';
    while (pos < LCD_COLS) display_line[pos++] = ' ';
    display_line[LCD_COLS] = '\0';

    lcd_gotoxy(0, 0);
    lcd_print_string(display_line);

    lcd_gotoxy(0, 1);
    if (has_result) {
        if (has_error) {
            lcd_print_string("Ans=ERROR       ");
        } else {
            char result_str[16];
            float_to_str(result, result_str);
            char ans_line[LCD_COLS + 1];
            snprintf(ans_line, sizeof(ans_line), "Ans=%-12s", result_str);
            ans_line[LCD_COLS] = '\0';
            lcd_print_string(ans_line);
        }
    } else {
        lcd_print_string("                ");
    }
}

/*=============================================================
 *  HAM show()
 *=============================================================*/
static void show(void) {
    if (!pwr) {
        lcd_gotoxy(0, 0); lcd_print_string("MAY TINH DANG TAT");
        lcd_gotoxy(0, 1); lcd_print_string("Nhan PWR de bat ");
        return;
    }
    if (opt_menu) {
        lcd_gotoxy(0, 0); lcd_print_string("OPTION:          ");
        lcd_gotoxy(1, 0); lcd_print_string("1.DEG   2.RAD    ");
        lcd_gotoxy(0, 1);
        if (deg_mode) lcd_print_string("Hien tai: DEG   ");
        else          lcd_print_string("Hien tai: RAD   ");
        return;
    }
    lcd_display_with_cursor();
}

/*=============================================================
 *  KIEM TRA CU PHAP - DA SUA CHO sqrt(a,b), log(a,b), ln(a)
 *=============================================================*/
static uint8_t is_binop(char c) {
    return (c=='+' || c=='-' || c=='*' || c=='/' || c=='^');
}

/* Dem so ngoac mo den khi gap ngoac dong tuong ung */
static int find_matching_paren(const char *expr, int start) {
    int depth = 1;
    int i = start;
    int len = strlen(expr);
    while (i < len && depth > 0) {
        if (expr[i] == '(') depth++;
        else if (expr[i] == ')') depth--;
        if (depth > 0) i++;
    }
    return (depth == 0) ? i : -1;
}

/* Kiem tra noi dung ben trong ngoac co dau phay khong */
static uint8_t has_comma_in_paren(const char *expr, int open_pos, int close_pos) {
    int depth = 0;
    for (int i = open_pos; i < close_pos; i++) {
        if (expr[i] == '(') depth++;
        else if (expr[i] == ')') depth--;
        else if (expr[i] == ',' && depth == 0) return 1;
    }
    return 0;
}

uint8_t check_syntax(const char *expr) {
    int len = (int)strlen(expr);
    if (len == 0) return 1;
    int ngoac = 0, i = 0;
    if (is_binop(expr[0]) && expr[0] != '-') return 1;

    while (i < len) {
        char c = expr[i];

        /* sin(x) */
        if (strncmp_P(&expr[i], PSTR("sin("), 4)==0) {
            if (i+4 < len && expr[i+4] == ')') return 1;
            ngoac++; i += 4; continue;
        }
        if (strncmp_P(&expr[i], PSTR("sin"), 3)==0 &&
            (i+3 >= len || expr[i+3] != '(')) return 1;

        /* cos(x) */
        if (strncmp_P(&expr[i], PSTR("cos("), 4)==0) {
            if (i+4 < len && expr[i+4] == ')') return 1;
            ngoac++; i += 4; continue;
        }
        if (strncmp_P(&expr[i], PSTR("cos"), 3)==0 &&
            (i+3 >= len || expr[i+3] != '(')) return 1;

        /* tan(x) */
        if (strncmp_P(&expr[i], PSTR("tan("), 4)==0) {
            if (i+4 < len && expr[i+4] == ')') return 1;
            ngoac++; i += 4; continue;
        }
        if (strncmp_P(&expr[i], PSTR("tan"), 3)==0 &&
            (i+3 >= len || expr[i+3] != '(')) return 1;

        /* sqrt(n,x) hoac sqrt(x) */
        if (strncmp_P(&expr[i], PSTR("sqrt("), 5)==0) {
            if (i+5 < len && expr[i+5] == ')') return 1;
            ngoac++; i += 5; continue;
        }
        if (strncmp_P(&expr[i], PSTR("sqrt"), 4)==0 &&
            (i+4 >= len || expr[i+4] != '(')) return 1;

        /* ln(x) - logarit tu nhien */
        if (strncmp_P(&expr[i], PSTR("ln("), 3)==0) {
            if (i+3 < len && expr[i+3] == ')') return 1;
            ngoac++; i += 3; continue;
        }
        if (strncmp_P(&expr[i], PSTR("ln"), 2)==0 &&
            (i+2 >= len || expr[i+2] != '(')) return 1;

        /* log(base,x) - logarit co so bat ky */
        if (strncmp_P(&expr[i], PSTR("log("), 4)==0) {
            if (i+4 < len && expr[i+4] == ')') return 1;
            ngoac++; i += 4; continue;
        }
        if (strncmp_P(&expr[i], PSTR("log"), 3)==0 &&
            (i+3 >= len || expr[i+3] != '(')) return 1;

        /* pi */
        if (strncmp_P(&expr[i], PSTR("pi"), 2)==0) {
            if (i > 0) {
                char p = expr[i-1];
                if (isdigit(p) || p == ')') return 1;
            }
            int j = i+2;
            if (j < len && (isdigit(expr[j]) || expr[j]=='(')) return 1;
            i += 2; continue;
        }

        /* e */
        if (c == 'e' && (i == 0 || !isalpha(expr[i-1]))) {
            if (i > 0) {
                char p = expr[i-1];
                if (isdigit(p) || p == ')') return 1;
            }
            int j = i+1;
            if (j < len && (isdigit(expr[j]) || expr[j]=='(')) return 1;
            i++; continue;
        }

        /* Ans */
        if (strncmp_P(&expr[i], PSTR("Ans"), 3)==0) {
            if (i > 0) {
                char p = expr[i-1];
                if (isdigit(p) || p == ')') return 1;
            }
            int j = i+3;
            if (j < len && (isdigit(expr[j]) || expr[j]=='(')) return 1;
            i += 3; continue;
        }

        /* So */
        if (isdigit(c) || c == '.') {
            int dot = 0, j = i;
            while (j < len && (isdigit(expr[j]) || expr[j]=='.')) {
                if (expr[j]=='.') dot++;
                j++;
            }
            if (dot > 1) return 1;
            if (j < len && expr[j]=='(') return 1;
            i = j; continue;
        }

        /* Toan tu 2 ngoi */
        if (is_binop(c)) {
            if (c == '-') {
                if (i == 0) { i++; continue; }
                char p = expr[i-1];
                if (is_binop(p) || p == '(' || p == ',') { i++; continue; }
            }
            if (i == 0) return 1;
            if (i > 0 && is_binop(expr[i-1]) && c != '-') return 1;
            if (i == len-1) return 1;
            if (i+1 < len && expr[i+1] == ')') return 1;
            i++; continue;
        }

        /* Dau phay - chi hop le trong ngoac ham */
        if (c == ',') {
            if (ngoac <= 0) return 1;  /* comma ngoai ngoac */
            if (i == 0 || i == len-1) return 1;
            char prev = expr[i-1];
            char next = expr[i+1];
            if (prev == '(' || prev == ',') return 1;
            if (next == ')' || next == ',') return 1;
            i++; continue;
        }

        if (c == '(') {
            ngoac++;
            if (i+1 < len && expr[i+1] == ')') return 1;
            i++; continue;
        }
        if (c == ')') {
            ngoac--;
            if (ngoac < 0) return 1;
            int j = i+1;
            if (j < len && (isdigit(expr[j]) || expr[j]=='(')) return 1;
            i++; continue;
        }
        return 1;
    }
    if (is_binop(expr[len-1])) return 1;
    if (ngoac != 0) return 1;
    return 0;
}

/*=============================================================
 *  TINH TOAN - SHUNTING-YARD VOI HAM 2 THAM SO
 *
 *  Cac ham:
 *    sin(x), cos(x), tan(x) - luong giac
 *    ln(x)                  - log tu nhien
 *    sqrt(x) hoac sqrt(n,x) - can bac 2 hoac can bac n
 *    log(b,x)               - log co so b cua x
 *=============================================================*/
static float   val_stk[STACK_SIZE];
static char    op_stk[STACK_SIZE];
static uint8_t arg_cnt[STACK_SIZE];  /* dem so tham so cho ham */
static int8_t  vt = -1, ot = -1;
static uint8_t calc_err = 0;

static uint8_t prec(char op) {
    switch(op) {
        case '+': case '-': return 1;
        case '*': case '/': return 2;
        case '^': return 3;
        case 's': case 'c': case 't':  /* sin, cos, tan */
        case 'q': case 'L': case 'n':  /* sqrt, log, ln */
            return 4;
        default: return 0;
    }
}

static uint8_t is_func(char op) {
    return (op=='s' || op=='c' || op=='t' || op=='q' || op=='L' || op=='n');
}

static void do_op(void) {
    if (ot < 0 || vt < 0) { calc_err = 1; return; }
    char op = op_stk[ot--];
    
    float b = val_stk[vt--];
    float a = 0.0f;
    uint8_t binary = (op=='+' || op=='-' || op=='*' || op=='/' || op=='^');
    
    if (binary) {
        if (vt < 0) { calc_err = 1; return; }
        a = val_stk[vt--];
    }
    
    float x = b;
    if (deg_mode && (op=='s' || op=='c' || op=='t'))
        x = b * (float)(M_PI / 180.0);
    
    float r = 0.0f;
    switch (op) {
        case '+': r = a + b; break;
        case '-': r = a - b; break;
        case '*': r = a * b; break;
        case '/':
            if (fabsf(b) < 1e-10f) { calc_err = 1; return; }
            r = a / b; break;
        case '^':
            if (a < 0.0f) {
                float ib = roundf(b);
                if (fabsf(b - ib) > 1e-6f) { calc_err = 1; return; }
            }
            r = powf(a, b);
            if (isnan(r) || isinf(r)) { calc_err = 1; return; }
            break;
        case 's': r = sinf(x); break;
        case 'c': r = cosf(x); break;
        case 't':
            if (deg_mode) {
                float deg = fmodf(b, 180.0f);
                if (deg < 0.0f) deg += 180.0f;
                if (fabsf(deg - 90.0f) < 1e-4f) { calc_err = 1; return; }
            } else {
                float rad = fmodf(x, (float)M_PI);
                if (rad < 0.0f) rad += (float)M_PI;
                if (fabsf(rad - ((float)M_PI / 2.0f)) < 1e-6f) { calc_err = 1; return; }
            }
            r = tanf(x);
            break;
        case 'n':  /* ln - logarit tu nhien */
            if (b <= 0.0f) { calc_err = 1; return; }
            r = logf(b);
            break;
        default:
            calc_err = 1; return;
    }
    
    if (vt >= STACK_SIZE-1) { calc_err = 1; return; }
    if (fabsf(r) < 1e-6f) r = 0.0f;
    val_stk[++vt] = r;
}

/* Xu ly ham 2 tham so: sqrt(n,x) va log(b,x) */
static void do_func_2arg(char fn) {
    if (vt < 1) { calc_err = 1; return; }
    float arg2 = val_stk[vt--];  /* tham so thu 2 (x) */
    float arg1 = val_stk[vt--];  /* tham so thu 1 (n hoac b) */
    float r = 0.0f;
    
    switch (fn) {
        case 'q':  /* sqrt(n, x) - can bac n cua x */
            if (fabsf(arg1) < 1e-10f) { calc_err = 1; return; }  /* bac 0 */
            if (arg2 < 0.0f) {
                /* Can bac chan cua so am -> loi */
                float n_int = roundf(arg1);
                if (fabsf(arg1 - n_int) < 1e-6f) {
                    int n = (int)n_int;
                    if (n % 2 == 0) { calc_err = 1; return; }
                    /* Can bac le cua so am */
                    r = -powf(-arg2, 1.0f / arg1);
                } else {
                    calc_err = 1; return;
                }
            } else {
                r = powf(arg2, 1.0f / arg1);
            }
            break;
        case 'L':  /* log(base, x) - log co so base cua x */
            if (arg1 <= 0.0f || fabsf(arg1 - 1.0f) < 1e-10f) { calc_err = 1; return; }
            if (arg2 <= 0.0f) { calc_err = 1; return; }
            r = logf(arg2) / logf(arg1);
            break;
        default:
            calc_err = 1; return;
    }
    
    if (isnan(r) || isinf(r)) { calc_err = 1; return; }
    if (vt >= STACK_SIZE-1) { calc_err = 1; return; }
    if (fabsf(r) < 1e-6f) r = 0.0f;
    val_stk[++vt] = r;
}

/* Xu ly ham 1 tham so: sqrt(x), ln(x) */
static void do_func_1arg(char fn) {
    if (vt < 0) { calc_err = 1; return; }
    float x = val_stk[vt--];
    float r = 0.0f;
    
    switch (fn) {
        case 'q':  /* sqrt(x) - can bac 2 */
            if (x < -1e-6f) { calc_err = 1; return; }
            if (fabsf(x) < 1e-6f) x = 0.0f;
            r = sqrtf(x);
            break;
        case 'n':  /* ln(x) */
            if (x <= 0.0f) { calc_err = 1; return; }
            r = logf(x);
            break;
        case 'L':  /* log(x) khi chi co 1 tham so -> log10 */
            if (x <= 0.0f) { calc_err = 1; return; }
            r = log10f(x);
            break;
        default:
            calc_err = 1; return;
    }
    
    if (isnan(r) || isinf(r)) { calc_err = 1; return; }
    if (vt >= STACK_SIZE-1) { calc_err = 1; return; }
    if (fabsf(r) < 1e-6f) r = 0.0f;
    val_stk[++vt] = r;
}

float solve(const char *expr) {
    vt = -1; ot = -1; calc_err = 0;
    memset(arg_cnt, 0, sizeof(arg_cnt));
    
    int len = (int)strlen(expr);
    int i = 0;
    
    while (i < len && !calc_err) {
        char c = expr[i];
        
        /* Ans */
        if (strncmp_P(&expr[i], PSTR("Ans"), 3)==0) {
            if (vt >= STACK_SIZE-1) { calc_err=1; break; }
            val_stk[++vt] = ans; i += 3; continue;
        }
        
        /* pi */
        if (strncmp_P(&expr[i], PSTR("pi"), 2)==0) {
            if (vt >= STACK_SIZE-1) { calc_err=1; break; }
            val_stk[++vt] = (float)M_PI; i += 2; continue;
        }
        
        /* e (chi khi khong phai phan cua tu khac) */
        if (c == 'e' && (i == 0 || !isalpha(expr[i-1])) && 
            (i+1 >= len || !isalpha(expr[i+1]))) {
            if (vt >= STACK_SIZE-1) { calc_err=1; break; }
            val_stk[++vt] = (float)M_E; i++; continue;
        }
        
        /* Cac ham */
        {
            char fn = 0; int skip = 0;
            if      (strncmp_P(&expr[i], PSTR("sin("),  4)==0) { fn='s'; skip=4; }
            else if (strncmp_P(&expr[i], PSTR("cos("),  4)==0) { fn='c'; skip=4; }
            else if (strncmp_P(&expr[i], PSTR("tan("),  4)==0) { fn='t'; skip=4; }
            else if (strncmp_P(&expr[i], PSTR("sqrt("), 5)==0) { fn='q'; skip=5; }
            else if (strncmp_P(&expr[i], PSTR("log("),  4)==0) { fn='L'; skip=4; }
            else if (strncmp_P(&expr[i], PSTR("ln("),   3)==0) { fn='n'; skip=3; }
            
            if (fn) {
                if (ot >= STACK_SIZE-2) { calc_err=1; break; }
                op_stk[++ot] = fn;
                arg_cnt[ot] = 1;  /* bat dau voi 1 tham so */
                op_stk[++ot] = '(';
                i += skip; continue;
            }
        }
        
        /* So (bao gom so am unary) */
        if (isdigit(c) || c=='.' ||
            (c=='-' && (i==0 || expr[i-1]=='(' || expr[i-1]==',' || is_binop(expr[i-1])))) {
            
            /* Unary minus truoc ngoac hoac ham */
            if (c=='-' && (i==0 || expr[i-1]=='(' || expr[i-1]==',' || is_binop(expr[i-1]))) {
                if (i+1 < len &&
                    (expr[i+1]=='(' ||
                     strncmp_P(&expr[i+1], PSTR("sin("),4)==0 ||
                     strncmp_P(&expr[i+1], PSTR("cos("),4)==0 ||
                     strncmp_P(&expr[i+1], PSTR("tan("),4)==0 ||
                     strncmp_P(&expr[i+1], PSTR("sqrt("),5)==0 ||
                     strncmp_P(&expr[i+1], PSTR("log("),4)==0 ||
                     strncmp_P(&expr[i+1], PSTR("ln("),3)==0 ||
                     strncmp_P(&expr[i+1], PSTR("pi"),2)==0 ||
                     expr[i+1]=='e' ||
                     strncmp_P(&expr[i+1], PSTR("Ans"),3)==0)) {
                    
                    if (vt >= STACK_SIZE-1) { calc_err = 1; break; }
                    val_stk[++vt] = 0.0f;
                    
                    while (ot >= 0 && op_stk[ot] != '(' && prec(op_stk[ot]) >= prec('-')) {
                        do_op();
                        if (calc_err) break;
                    }
                    if (calc_err) break;
                    
                    if (ot >= STACK_SIZE-1) { calc_err = 1; break; }
                    op_stk[++ot] = '-';
                    i++;
                    continue;
                }
            }
            
            /* Doc so */
            char buf[20];
            int k = 0;
            if (c=='-') buf[k++] = expr[i++];
            while (i < len && (isdigit(expr[i]) || expr[i]=='.')) {
                buf[k++] = expr[i++];
            }
            buf[k] = '\0';
            
            if (vt >= STACK_SIZE-1) { calc_err = 1; break; }
            val_stk[++vt] = (float)atof(buf);
            continue;
        }
        
        /* Dau phay - tang so tham so cua ham */
        if (c == ',') {
            /* Pop den khi gap '(' */
            while (ot >= 0 && op_stk[ot] != '(') {
                do_op();
                if (calc_err) break;
            }
            if (calc_err) break;
            
            /* Tim ham tuong ung va tang dem tham so */
            if (ot >= 1 && is_func(op_stk[ot-1])) {
                arg_cnt[ot-1]++;
            }
            i++; continue;
        }
        
        /* Ngoac mo */
        if (c == '(') {
            if (ot >= STACK_SIZE-1) { calc_err=1; break; }
            op_stk[++ot] = '(';
            i++; continue;
        }
        
        /* Ngoac dong */
        if (c == ')') {
            while (ot >= 0 && op_stk[ot] != '(') {
                do_op();
                if (calc_err) break;
            }
            if (calc_err) break;
            if (ot < 0) { calc_err=1; break; }
            ot--;  /* Bo '(' */
            
            /* Kiem tra xem co ham truoc '(' khong */
            if (ot >= 0 && is_func(op_stk[ot])) {
                char fn = op_stk[ot];
                uint8_t nargs = arg_cnt[ot];
                ot--;
                
                if (nargs == 2) {
                    /* Ham 2 tham so */
                    if (fn == 'q' || fn == 'L') {
                        do_func_2arg(fn);
                    } else {
                        calc_err = 1;
                    }
                } else if (nargs == 1) {
                    /* Ham 1 tham so */
                    if (fn == 's' || fn == 'c' || fn == 't') {
                        /* sin, cos, tan */
                        float x = val_stk[vt];
                        if (deg_mode) x = x * (float)(M_PI / 180.0);
                        float r = 0.0f;
                        
                        if (fn == 's') r = sinf(x);
                        else if (fn == 'c') r = cosf(x);
                        else if (fn == 't') {
                            if (deg_mode) {
                                float deg = fmodf(val_stk[vt], 180.0f);
                                if (deg < 0.0f) deg += 180.0f;
                                if (fabsf(deg - 90.0f) < 1e-4f) { calc_err = 1; break; }
                            } else {
                                float rad = fmodf(x, (float)M_PI);
                                if (rad < 0.0f) rad += (float)M_PI;
                                if (fabsf(rad - ((float)M_PI / 2.0f)) < 1e-6f) { calc_err = 1; break; }
                            }
                            r = tanf(x);
                        }
                        if (fabsf(r) < 1e-6f) r = 0.0f;
                        val_stk[vt] = r;
                    } else {
                        do_func_1arg(fn);
                    }
                } else {
                    calc_err = 1;
                }
                if (calc_err) break;
            }
            i++; continue;
        }
        
        /* Toan tu 2 ngoi */
        if (is_binop(c)) {
            uint8_t right = (c == '^');
            while (ot >= 0 && op_stk[ot] != '(' &&
                   (right ? prec(op_stk[ot]) > prec(c) : prec(op_stk[ot]) >= prec(c))) {
                do_op();
                if (calc_err) break;
            }
            if (calc_err) break;
            if (ot >= STACK_SIZE-1) { calc_err=1; break; }
            op_stk[++ot] = c;
            i++; continue;
        }
        
        i++;
    }
    
    /* Xu ly cac toan tu con lai */
    while (ot >= 0 && !calc_err) {
        if (op_stk[ot] == '(') {
            calc_err = 1;
            break;
        }
        do_op();
    }
    
    if (calc_err || vt != 0) return 0.0f;
    return val_stk[0];
}

/*=============================================================
 *  LICH SU
 *=============================================================*/
static void hist_push(void) {
    if (strlen(s) == 0) return;
    if (hist_cnt < HISTORY_MAX) {
        strcpy(hist[hist_cnt++], s);
    } else {
        for (uint8_t k = 1; k < HISTORY_MAX; k++)
            strcpy(hist[k-1], hist[k]);
        strcpy(hist[HISTORY_MAX-1], s);
    }
    hist_pos = (int8_t)hist_cnt;
}

static void hist_load(int8_t pos) {
    if (pos < 0 || pos >= (int8_t)hist_cnt) return;
    strcpy(s, hist[pos]);
    cur = (uint8_t)strlen(s);
    has_result = 0;
}

/*=============================================================
 *  CHEN / XOA KY TU
 *=============================================================*/
static void insert_str(const char *text) {
    uint8_t tl = (uint8_t)strlen(text);
    uint8_t sl = (uint8_t)strlen(s);
    if ((uint8_t)(sl + tl) >= MAX) return;
    memmove(&s[cur + tl], &s[cur], sl - cur + 1);
    memcpy(&s[cur], text, tl);
    cur += tl;
    has_result = 0; has_error = 0;
}

static void do_backspace(void) {
    if (cur == 0) return;
    uint8_t sl = (uint8_t)strlen(s);
    memmove(&s[cur-1], &s[cur], sl - cur + 1);
    cur--;
    has_result = 0;
}

/*=============================================================
 *  VONG LAP CHINH
 *=============================================================*/
int main(void) {
    keypad_init();
    lcd_init();
    timer1_init();
    sei();
    show();

    while (1) {
        if (g_autooff) {
            g_autooff = 0;
            if (pwr) {
                pwr = 0; opt_menu = 0;
                s[0] = '\0'; cur = 0;
                has_result = 0; has_error = 0;
                show();
            }
        }
        if (g_blink_flag && pwr && !opt_menu) {
            g_blink_flag = 0; show();
        }

        char key = keypad_scan();
        if (!key) { _delay_ms(5); continue; }
        reset_idle();

        /* PWR */
        if (key == 'p') {
            pwr = !pwr; opt_menu = 0;
            s[0] = '\0'; cur = 0;
            has_result = 0; has_error = 0;
            show(); continue;
        }
        if (!pwr) continue;

        /* OPTION MENU */
        if (key == 'o') { opt_menu = !opt_menu; show(); continue; }
        if (opt_menu) {
            if      (key == '1') deg_mode = 1;
            else if (key == '2') deg_mode = 0;
            opt_menu = 0; show(); continue;
        }

        /* CLR - xoa het */
        if (key == '!') {
            s[0] = '\0'; cur = 0;
            has_result = 0; has_error = 0;
            show(); continue;
        }

        /* DEL - xoa tung ky tu */
        if (key == '\b') { do_backspace(); show(); continue; }

        /* Di chuyen cursor */
        if (key == 'L') { if (cur > 0) cur--; show(); continue; }
        if (key == 'R') { if (cur < (uint8_t)strlen(s)) cur++; show(); continue; }

        /* Lich su */
        if (key == 'U') {
            if (hist_cnt == 0) continue;
            if (hist_pos > 0) hist_pos--; else hist_pos = 0;
            hist_load(hist_pos); show(); continue;
        }
        if (key == 'V') {
            if (hist_cnt == 0) continue;
            if (hist_pos < (int8_t)hist_cnt - 1) {
                hist_pos++; hist_load(hist_pos);
            } else {
                hist_pos = (int8_t)hist_cnt;
                s[0] = '\0'; cur = 0; has_result = 0;
            }
            show(); continue;
        }

        /* TINH KET QUA */
        if (key == '=') {
            if (strlen(s) == 0) continue;
            if (check_syntax(s)) {
                has_result = 1; has_error = 1;
                hist_push(); show(); continue;
            }
            result = solve(s);
            has_error = calc_err;
            if (!has_error) ans = result;
            has_result = 1;
            hist_push(); show(); continue;
        }

        /* CAC HAM VA HANG SO */
        switch (key) {
            case 's': insert_str("sin(");   break;
            case 'c': insert_str("cos(");   break;
            case 't': insert_str("tan(");   break;
            case 'q': insert_str("sqrt(");  break;
            case 'l': insert_str("ln(");    break;  /* ln - log tu nhien */
            case 'h': insert_str("log(");   break;  /* log - log co so bat ky */
            case 'i': insert_str("pi");     break;
            case 'e': insert_str("e");      break;
            case 'a': insert_str("Ans");    break;
            case ',':                               /* Dau phay cho ham 2 tham so */
                {
                    char tmp[2] = {',', '\0'};
                    insert_str(tmp);
                }
                break;
            default:
                if (isdigit(key) || key=='.' ||
                    key=='+' || key=='-' ||
                    key=='*' || key=='/' ||
                    key=='^' || key=='(' ||
                    key==')') {
                    char tmp[2] = {key, '\0'};
                    insert_str(tmp);
                }
                break;
        }
        show();
    }
    return 0;
}

