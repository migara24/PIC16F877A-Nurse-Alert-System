// ============================================================================
// Project: Nurse Alert System (PIC16F877A)
// Clock: 20.0 MHz
// Output Module: PCF8574 I2C + 16x2 LCD (LM016L)
// ============================================================================

#define PCF8574_ADDR 0x4E  // I2C Write Address (A0=1, A1=1, A2=1)

// Hardware Pin Definitions
sbit BUZZER_PIN at RD7_bit;
sbit BUZZER_TRIS at TRISD7_bit;

sbit RESET_PIN at RD6_bit;
sbit RESET_TRIS at TRISD6_bit;

// Function Prototypes
void Init_Hardware();
void Read_Buttons();
void Update_Display();
void Process_Reset();

// I2C LCD Low-Level Functions (Inlined to prevent call stack overflow)
inline void PCF8574_Write(char dat) {
    I2C1_Start();
    I2C1_Wr(PCF8574_ADDR);
    I2C1_Wr(dat);
    I2C1_Stop();
    Delay_us(50);
}

inline void LCD_I2C_Nibble(char nibble, char rs) {
    char dat = (nibble & 0xF0) | (rs ? 0x01 : 0x00) | 0x08; // Backlight bit set
    PCF8574_Write(dat | 0x04); // Enable HIGH
    Delay_us(50);
    PCF8574_Write(dat & ~0x04); // Enable LOW
    Delay_us(50);
}

inline void LCD_I2C_Cmd(char cmd) {
    LCD_I2C_Nibble(cmd & 0xF0, 0);
    LCD_I2C_Nibble((cmd << 4) & 0xF0, 0);
    Delay_ms(2);
}

inline void LCD_I2C_Char(char ch) {
    LCD_I2C_Nibble(ch & 0xF0, 1);
    LCD_I2C_Nibble((ch << 4) & 0xF0, 1);
    Delay_us(100);
}

inline void LCD_I2C_Init() {
    Delay_ms(50);
    LCD_I2C_Nibble(0x30, 0); Delay_ms(5);
    LCD_I2C_Nibble(0x30, 0); Delay_us(200);
    LCD_I2C_Nibble(0x30, 0); Delay_us(200);
    LCD_I2C_Nibble(0x20, 0); Delay_ms(5); // 4-bit mode

    LCD_I2C_Cmd(0x28); // 2 Lines, 5x8 Font
    LCD_I2C_Cmd(0x0C); // Display ON, Cursor OFF
    LCD_I2C_Cmd(0x06); // Entry Mode Auto Increment
    LCD_I2C_Cmd(0x01); // Clear Display
    Delay_ms(2);
}

inline void LCD_I2C_SetCursor(char row, char col) {
    char addr = (row == 1) ? (0x80 + (col - 1)) : (0xC0 + (col - 1));
    LCD_I2C_Cmd(addr);
}

inline void LCD_I2C_Print(char row, char col, char *str) {
    LCD_I2C_SetCursor(row, col);
    while (*str) {
        LCD_I2C_Char(*str++);
    }
}

// Queue Variables
unsigned short alertQueue[10];
unsigned short queueCount = 0;

// State tracking variables initialized to force the first update
unsigned short lastQueueCount = 255;
unsigned short lastTopBed = 255;

void main() {
    Init_Hardware();

    // 1. Initialize LCD and write text IMMEDIATELY
    LCD_I2C_Init();
    LCD_I2C_Print(1, 1, "   NURSE ALERT  ");
    LCD_I2C_Print(2, 1, " SYSTEM IS READY");

    // 2. NOW run the 1-second startup beep while text is already visible
    BUZZER_PIN = 1;
    Delay_ms(1000);
    BUZZER_PIN = 0;

    // 3. Hold remaining time so user gets full 1.5s total view before clear
    Delay_ms(1500);

    // 4. Clear screen to blank state
    LCD_I2C_Cmd(0x01);
    Delay_ms(2);

    while (1) {
        Read_Buttons();
        Process_Reset();
        Update_Display();
        Delay_ms(100);
    }
}

void Init_Hardware() {
    ADCON1 = 0x06; // Configure PORTA & PORTE as digital I/O
    CMCON  = 0x07; // Disable comparators

    TRISA = 0x3F;  // RA0-RA5 as inputs (Beds 1 to 6)
    TRISB = 0xCF;  // RB0, RB3, RB6, RB7 as inputs (Beds 7 to 10)
    TRISD = 0x40;  // RD6 input (Reset), RD7 output (Buzzer)

    BUZZER_PIN = 0;

    I2C1_Init(100000); // Initialize I2C at 100 kHz
}

void Read_Buttons() {
    unsigned short i, bedNum = 0;

    // Check PORTA (Beds 1 to 6)
    if (PORTA.F0) bedNum = 1;
    else if (PORTA.F1) bedNum = 2;
    else if (PORTA.F2) bedNum = 3;
    else if (PORTA.F3) bedNum = 4;
    else if (PORTA.F4) bedNum = 5;
    else if (PORTA.F5) bedNum = 6;

    // Check PORTB (Beds 7 to 10)
    else if (PORTB.F7) bedNum = 7;
    else if (PORTB.F6) bedNum = 8;
    else if (PORTB.F3) bedNum = 9;
    else if (PORTB.F0) bedNum = 10;

    if (bedNum > 0) {
        // Prevent duplicate queue entries
        for (i = 0; i < queueCount; i++) {
            if (alertQueue[i] == bedNum) return;
        }
        // Push to queue if space is available
        if (queueCount < 10) {
            alertQueue[queueCount] = bedNum;
            queueCount++;
        }
    }
}

void Process_Reset() {
    unsigned short i;
    if (RESET_PIN == 1) {
        Delay_ms(20); // Debounce
        if (RESET_PIN == 1) {
            if (queueCount > 0) {
                // Shift FIFO queue left
                for (i = 0; i < queueCount - 1; i++) {
                    alertQueue[i] = alertQueue[i + 1];
                }
                queueCount--;
            }
            while (RESET_PIN == 1); // Wait for button release
        }
    }
}

void Update_Display() {
    // Check if queue count or current active bed changed
    if (queueCount == lastQueueCount && (queueCount == 0 || alertQueue[0] == lastTopBed)) {
        return;
    }

    if (queueCount == 0) {
        BUZZER_PIN = 0;      // Silence alarm
        LCD_I2C_Cmd(0x01);   // Clear LCD screen entirely -> BLANK
        Delay_ms(2);
        lastTopBed = 0;
    } else {
        BUZZER_PIN = 1;      // Activate alarm

        // Line 1: Primary active alert (16 chars total)
        LCD_I2C_SetCursor(1, 1);
        LCD_I2C_Print(1, 1, "ALERT: BED ");

        // Print 2-digit bed number (e.g., 01, 02, ..., 10)
        LCD_I2C_Char((alertQueue[0] / 10) + '0');
        LCD_I2C_Char((alertQueue[0] % 10) + '0');
        LCD_I2C_Print(1, 14, "   ");

        // Line 2: Pending status (16 chars total)
        if (queueCount >= 2) {
            LCD_I2C_Print(2, 1, "PENDING: ");
            LCD_I2C_Char((queueCount - 1) + '0');
            LCD_I2C_Print(2, 11, " BEDS ");
        } else {
            LCD_I2C_Print(2, 1, "NO MORE PENDING ");
        }

        lastTopBed = alertQueue[0];
    }

    // Cache current queue state
    lastQueueCount = queueCount;
}