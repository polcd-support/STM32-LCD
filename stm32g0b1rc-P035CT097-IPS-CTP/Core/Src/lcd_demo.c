#include "lcd_demo.h"

#include "lcd.h"
#include "ft6236.h"
#include "stdlib.h"
#include "pic.h"


typedef enum {
    STATE_LOGO,
    STATE_TEXT,
    STATE_IMAGE,
	STATE_COLOR_FULL,
    STATE_COLOR_BAR,
    STATE_GRAYSCALE,
    STATE_COUNTDOWN,
    STATE_HANDWRITING
} AppState;

AppState g_state = STATE_LOGO;
uint32_t g_state_timer = 0;
uint8_t g_img_index = 0;
uint8_t color_full_index = 0;
uint8_t g_countdown = 3;
extern const uint8_t gImage_logo[];
//extern const unsigned char gImage_img1[],gImage_img2[],gImage_img3[];

uint8_t IsTouchInButton(uint16_t x, uint16_t y) ;


void LCD_DEMO(void)
{

	LCD_Init();
	FT6236_Init();
	LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
	delay_ms(100);
	LCD_BLK_Set();//打开背光
	
	static uint16_t lastX,lastY;
	while (1)
	{
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
        	FT6236_Get_Touch_Data(); // 更新触摸坐标
        switch (g_state) {
            case STATE_LOGO:
				LCD_ShowPicture((SCREEN_WIDTH - 240) / 2, (SCREEN_HEIGHT - 220) / 2, 240, 220, gImage_logo);
                
                if (HAL_GetTick() - g_state_timer > LOGO_DURATION) {
                    LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                    g_state = STATE_TEXT;
                    g_state_timer = HAL_GetTick();
                }
                break;
                
            case STATE_TEXT:
                LCD_ShowString(60, 80, "STM32 Display", WHITE, BLACK, 24, 0);
                LCD_ShowString(40, 130, "P035CT097 IPS CTP", BLUE, BLACK, 16, 0);
                LCD_ShowChinese(96, 180, "浦洋液晶", RED, BLACK, 32, 0);
                
                if (HAL_GetTick() - g_state_timer > TEXT_DURATION) {
                    LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                    g_state = STATE_COLOR_FULL;
                    g_state_timer = HAL_GetTick();
                }
                break;
                
            case STATE_IMAGE:
                switch (g_img_index) {
//					case 0: LCD_ShowPicture(0, 0, 239, 279, gImage_img1); break;
//					case 1: LCD_ShowPicture(0, 0, 239, 279, gImage_img2); break;
//					case 2: LCD_ShowPicture(0, 0, 239, 171, gImage_img3); break;

                }
                
                if (HAL_GetTick() - g_state_timer > IMAGE_INTERVAL) {
                    if (++g_img_index > 2) {
                        g_state = STATE_COLOR_BAR;
                        g_img_index = 0;
                    }
                    LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                    g_state_timer = HAL_GetTick();
                }
                break;
            case STATE_COLOR_FULL:
				switch (color_full_index) {
					case 0: LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, RED); break;
					case 1: LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, GREEN); break;
					case 2: LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLUE); break;
					case 3: LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, WHITE); break;
					case 4: LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK); break;
				}
                
				if (HAL_GetTick() - g_state_timer > COLOR_FULL_INTERVAL) {
					if (++color_full_index > 4) {
						g_state = STATE_COLOR_BAR;
						color_full_index = 0;
					}
					g_state_timer = HAL_GetTick();
				}
				break;  
            case STATE_COLOR_BAR:
                DrawColorBars();
                if (HAL_GetTick() - g_state_timer > EFFECT_DURATION) {
                    LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                    g_state = STATE_GRAYSCALE;
                    g_state_timer = HAL_GetTick();
                }
                break;
                
            case STATE_GRAYSCALE:
                DrawGrayscale();
                if (HAL_GetTick() - g_state_timer > EFFECT_DURATION) {
                    LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                    g_state = STATE_HANDWRITING;
                    g_state_timer = HAL_GetTick();
					DrawClearButton();
                }
                break;
                
            case STATE_COUNTDOWN:
                LCD_ShowIntNum(100, 120, g_countdown, 1, RED, BLACK, 32);
                if (HAL_GetTick() - g_state_timer > 1000) {
                    if (--g_countdown == 0) {
                        LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
                        DrawClearButton();
                        g_state = STATE_HANDWRITING;
                    }
                    g_state_timer = HAL_GetTick();
                }
                break;
                
            case STATE_HANDWRITING:
                // 触摸绘图
				
				if (FT6236_Get_Touch_Count() > 0) {
					if(lastX != 0xFFFF && lastY != 0xFFFF) {
						// 使用Bresenham算法画线
						LCD_DrawThickLine(lastX, lastY, FT6236_Instance.X_Pos, FT6236_Instance.Y_Pos, WHITE,2);
					}
					lastX = FT6236_Instance.X_Pos;
					lastY = FT6236_Instance.Y_Pos;
					if (IsTouchInButton(lastX, lastY)) {
						LCD_FillRect_FastStatic(0, 0, SCREEN_WIDTH-1, SCREEN_HEIGHT-1, BLACK);
						DrawClearButton();
					}
				} else {
					lastX = lastY = 0xFFFF; // 手指抬起时重置
				}
                break;
        }
    }
}

uint8_t IsTouchInButton(uint16_t x, uint16_t y) {
    return (x >= SCREEN_WIDTH-BTN_WIDTH) && 
           (y >= SCREEN_HEIGHT-BTN_HEIGHT);
}



