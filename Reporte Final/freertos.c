/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

//Para el IMU
#include <math.h>
#include "bmi270.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef struct {
  float b0, b1, b2;
  float a1, a2;
  float z1, z2;
} Biquad_t;

static inline float Biquad_Process(Biquad_t *f, float x)
{
  float y = f->b0 * x + f->z1;
  f->z1 = f->b1 * x - f->a1 * y + f->z2;
  f->z2 = f->b2 * x - f->a2 * y;
  return y;
}


/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

//Frecuencia para mostrar 64 muestras, 250 Hz cubre 256ms
#define DSP_FS_HZ 250.0f

//IMU
#define BMI270_I2C_ADDR_7BIT  0x69U /* Cambiar a 0x69U si SDO esta en 3.3V */
#define BMI270_I2C_ADDR_HAL  (BMI270_I2C_ADDR_7BIT << 1)
#define BMI270_REG_CHIP_ID    0x00U
#define BMI270_REG_ACC_X_LSB  0x0CU
#define BMI270_REG_ACC_CONF   0x40U
#define BMI270_REG_ACC_RANGE  0x41U
#define BMI270_REG_PWR_CONF   0x7CU
#define BMI270_REG_PWR_CTRL   0x7DU



/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */


extern void DSP_Start_Acquisition(void);
extern volatile uint16_t *volatile dsp_active_block;
volatile float g_ppg_filtered = 0.0f;
volatile uint16_t g_bpm = 0U;
volatile uint16_t g_raw_adc = 0U;

volatile uint8_t g_measuring = 1U; /* 1 = midiendo ventana de 4s, 0 = mostrando promedio */
volatile uint8_t g_finger_detected = 0U; /* 1 = dedo puesto, 0 = sin dedo */
volatile float g_ac_p2p = 0.0f;

volatile float g_debug_dc = 0.0f;


#define OLED_I2C_ADDR_7BIT  0x3CU
#define OLED_I2C_ADDR_HAL   (OLED_I2C_ADDR_7BIT << 1)
#define OLED_WIDTH          128U
#define OLED_HEIGHT         64U
#define OLED_PAGES          (OLED_HEIGHT / 8U)

extern I2C_HandleTypeDef hi2c1;

//Sensor de pulso
extern volatile float g_ppg_filtered;
extern volatile uint16_t g_bpm;
extern volatile uint8_t g_measuring;
extern volatile uint8_t g_finger_detected;

#define IBI_BUFFER_SIZE 128U

volatile uint32_t g_ibi_ms = 0U;
volatile uint32_t g_ibi_count = 0U;
volatile uint32_t g_ibi_session = 0U;
volatile uint32_t g_ibi_buffer[IBI_BUFFER_SIZE] = {0U};

volatile uint32_t g_debug_peaks = 0U;
volatile uint32_t g_debug_dt = 0U;
volatile uint32_t g_debug_rejected = 0U;
volatile uint32_t g_debug_samples = 0U;

volatile float g_debug_env = 0.0f;
volatile float g_debug_trig = 0.0f;
volatile float g_debug_reset = 0.0f;
volatile uint8_t g_debug_armed = 0U;
volatile uint8_t g_debug_rising = 0U;

//Oled
static uint8_t oled_fb[OLED_WIDTH * OLED_PAGES];
static uint8_t oled_ready = 0U;

//IMU
volatile int16_t  g_ax = 0;
volatile int16_t  g_ay = 0;
volatile int16_t  g_az = 0;
volatile float    g_tilt_deg = 0.0f;
volatile uint8_t  g_posture_good = 1U;
volatile uint8_t  g_bmi270_ready = 0U;

static float g_tilt_x_ref = 0.0f;
static float g_tilt_y_ref = 0.0f;
static uint8_t g_tilt_calibrated = 0U;

static struct bmi2_dev g_bmi_dev;
static uint8_t g_bmi_i2c_addr = BMI2_I2C_SEC_ADDR; /* 0x69 con SDO a 3.3V */


static const uint8_t font5x7_digit(char c, uint8_t col)
{
  //NÚMEROS
  static const uint8_t d0[5] = {0x3E, 0x51, 0x49, 0x45, 0x3E};
  static const uint8_t d1[5] = {0x00, 0x42, 0x7F, 0x40, 0x00};
  static const uint8_t d2[5] = {0x42, 0x61, 0x51, 0x49, 0x46};
  static const uint8_t d3[5] = {0x21, 0x41, 0x45, 0x4B, 0x31};
  static const uint8_t d4[5] = {0x18, 0x14, 0x12, 0x7F, 0x10};
  static const uint8_t d5[5] = {0x27, 0x45, 0x45, 0x45, 0x39};
  static const uint8_t d6[5] = {0x3C, 0x4A, 0x49, 0x49, 0x30};
  static const uint8_t d7[5] = {0x01, 0x71, 0x09, 0x05, 0x03};
  static const uint8_t d8[5] = {0x36, 0x49, 0x49, 0x49, 0x36};
  static const uint8_t d9[5] = {0x06, 0x49, 0x49, 0x29, 0x1E};

  //LETRAS
  static const uint8_t cA[5] = {0x7E, 0x11, 0x11, 0x11, 0x7E};
  static const uint8_t cB[5] = {0x7F, 0x49, 0x49, 0x49, 0x36};
  static const uint8_t cD[5] = {0x7F, 0x41, 0x41, 0x22, 0x1C};
  static const uint8_t cE[5] = {0x7F, 0x49, 0x49, 0x41, 0x41};
  static const uint8_t cF[5] = {0x7F, 0x09, 0x09, 0x09, 0x01};
  static const uint8_t cI[5] = {0x00, 0x41, 0x7F, 0x41, 0x00};
  static const uint8_t cM[5] = {0x7F, 0x02, 0x0C, 0x02, 0x7F};
  static const uint8_t cN[5] = {0x7F, 0x04, 0x08, 0x10, 0x7F};
  static const uint8_t cO[5] = {0x3E, 0x41, 0x41, 0x41, 0x3E};
  static const uint8_t cP[5] = {0x7F, 0x09, 0x09, 0x09, 0x06};
  static const uint8_t cS[5] = {0x46, 0x49, 0x49, 0x49, 0x31};
  static const uint8_t cT[5] = {0x01, 0x01, 0x7F, 0x01, 0x01};
  static const uint8_t cU[5] = {0x7F, 0x40, 0x40, 0x40, 0x7F};
  static const uint8_t cL[5] = {0x7F, 0x40, 0x40, 0x40, 0x40};
  static const uint8_t cR[5] = {0x7F, 0x09, 0x19, 0x29, 0x46};
  static const uint8_t cJ[5] = {0x20, 0x40, 0x41, 0x3F, 0x01};


  static const uint8_t cCol[5]= {0x00, 0x36, 0x36, 0x00, 0x00};
  static const uint8_t cDash[5] = {0x08, 0x08, 0x08, 0x08, 0x08};
  static const uint8_t cSpc[5]= {0x00, 0x00, 0x00, 0x00, 0x00};


  if (col >= 5U) return 0x00U;
  switch (c)
  {
	 case '0': return d0[col];
	 case '1': return d1[col];
	 case '2': return d2[col];
	 case '3': return d3[col];
	 case '4': return d4[col];
	 case '5': return d5[col];
	 case '6': return d6[col];
	 case '7': return d7[col];
	 case '8': return d8[col];
	 case '9': return d9[col];
	 case 'A': return cA[col];
	 case 'B': return cB[col];
	 case 'D': return cD[col];
	 case 'E': return cE[col];
	 case 'I': return cI[col];
	 case 'M': return cM[col];
	 case 'N': return cN[col];
	 case 'O': return cO[col];
	 case 'P': return cP[col];
	 case 'F': return cF[col];
	 case 'S': return cS[col];
	 case 'T': return cT[col];
	 case 'U': return cU[col];
	 case 'L': return cL[col];
	 case 'J': return cJ[col];
	 case 'R': return cR[col];
	 case ':': return cCol[col];
	 case '-': return cDash[col];
	 default:  return cSpc[col];
  }
}

static void OLED_SetPixel(uint8_t x, uint8_t y)
{
  if (x >= OLED_WIDTH || y >= OLED_HEIGHT) return;
  oled_fb[(y / 8U) * OLED_WIDTH + x] |= (uint8_t)(1U << (y % 8U));
}

static void OLED_DrawText1x(const char *str, uint8_t x0, uint8_t y0)
{
  uint8_t cursor_x = x0;
  for (uint8_t idx = 0U; str[idx] != '\0'; idx++)
  {
    for (uint8_t c = 0U; c < 5U; c++)
    {
      uint8_t bits = font5x7_digit(str[idx], c);
      for (uint8_t r = 0U; r < 7U; r++)
      {
        if (bits & (uint8_t)(1U << r))
        {
          OLED_SetPixel((uint8_t)(cursor_x + c), (uint8_t)(y0 + r));
        }
      }
    }
    cursor_x = (uint8_t)(cursor_x + 6U);
  }
}

static void OLED_GetTimeHHMM(char out[9])
{
  extern RTC_HandleTypeDef hrtc;
  RTC_TimeTypeDef sTime = {0};
  RTC_DateTypeDef sDate = {0};

  if (HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN) == HAL_OK)
  {
    (void)HAL_RTC_GetDate(&hrtc, &sDate, RTC_FORMAT_BIN);
    out[0] = (char)('0' + ((sTime.Hours / 10U) % 10U));
    out[1] = (char)('0' + (sTime.Hours % 10U));
    out[2] = ':';
    out[3] = (char)('0' + ((sTime.Minutes / 10U) % 10U));
    out[4] = (char)('0' + (sTime.Minutes % 10U));
    out[5] = ':';
    out[6] = (char)('0' + ((sTime.Seconds / 10U) % 10U));
    out[7] = (char)('0' + (sTime.Seconds % 10U));
    out[8] = '\0';
    return;
  }

  out[0] = '0';
  out[1] = '0';
  out[2] = ':';
  out[3] = '0';
  out[4] = '0';
  out[5] = ':';
  out[6] = '0';
  out[7] = '0';
  out[8] = '\0';
}

static int8_t Predict_Mood(uint16_t bpm, uint8_t posture_ok, uint8_t finger_ok)
{
  static uint8_t bpm_band = 1U; /* 0 = bajo, 1 = normal, 2 = alto */

  if (!finger_ok || (bpm == 0U))
  {
    bpm_band = 1U;
    return -1;
  }

  /* Histeresis suave para evitar cambios bruscos en los bordes */
  if (bpm_band == 0U)
  {
    if (bpm >= 95U)      bpm_band = 2U;
    else if (bpm >= 67U) bpm_band = 1U;
  }
  else if (bpm_band == 2U)
  {
    if (bpm <= 64U)      bpm_band = 0U;
    else if (bpm <= 91U) bpm_band = 1U;
  }
  else /* bpm_band == 1U */
  {
    if (bpm < 65U)       bpm_band = 0U;
    else if (bpm >= 95U) bpm_band = 2U;
  }

  if (bpm_band == 2U)
  {
    return 2; /* Enojado / enfadado */
  }
  if (bpm_band == 1U)
  {
    return posture_ok ? 1 : 0; /* Feliz con buena postura, Triste con mala */
  }
  return 0; /* Triste con pulso bajo */
}


/* Dibuja X o corazon simple en la columna derecha */
static void OLED_DrawStatusIcon(uint8_t measuring_active, uint8_t pulse_phase)
{
  uint8_t cx = 105U;
  uint8_t cy = 23U;

  if (measuring_active)
  {
    /* Corazon compacto con ligero latido */
	float scale = pulse_phase ? 5.8f : 5.2f;

    //int8_t s = pulse_phase ? 1 : 0;
    for (int8_t dy = -6; dy <= 6; dy++)
    {
      for (int8_t dx = -7; dx <= 7; dx++)
      {
        float x = (float)dx / scale;
        float y = (float)(-dy) / scale;
        float a = x * x + y * y - 1.0f;
        if ((a * a * a - x * x * y * y * y) <= 0.0f)
        {
          int16_t px = (int16_t)cx + dx;
		  int16_t py = (int16_t)cy + dy;
		  if ((px >= 85) && (px <= 126) && (py >= 10) && (py <= 42))
		  {
          OLED_SetPixel((uint8_t)(cx + dx), (uint8_t)(cy + dy));
		  }
        }
      }
    }
  }
  else
  {
    /* "X" cuando no esta midiendo */
    for (int8_t k = -5; k <= 5; k++)
    {
      OLED_SetPixel((uint8_t)(cx + k), (uint8_t)(cy + k));
      OLED_SetPixel((uint8_t)(cx + k), (uint8_t)(cy - k));
    }
  }
}

/* Dibuja las 3 caritas abajo a la derecha: 0=triste, 1=feliz, 2=enojado.
   active_mood = -1 deja las 3 "apagadas" (punteadas). */
static void OLED_DrawMoodFaces(int8_t active_mood)
{
  const uint8_t centers_x[3] = {92U, 106U, 120U};
  const uint8_t cy = 53U;

  for (uint8_t m = 0U; m < 3U; m++)
  {
    uint8_t x0 = centers_x[m];
    uint8_t bright = (active_mood == (int8_t)m) ? 1U : 0U;

    /* Circulo de cara (radio 5 px) */
    for (int8_t dx = -5; dx <= 5; dx++)
    {
      for (int8_t dy = -5; dy <= 5; dy++)
      {
        int16_t d2 = dx * dx + dy * dy;
        if (d2 >= 18 && d2 <= 28)
        {
          if (bright || (((dx + dy) & 1) == 0))
          {
            OLED_SetPixel((uint8_t)(x0 + dx), (uint8_t)(cy + dy));
          }
        }
      }
    }

    /* Ojos */
    OLED_SetPixel((uint8_t)(x0 - 2U), (uint8_t)(cy - 1U));
    OLED_SetPixel((uint8_t)(x0 + 2U), (uint8_t)(cy - 1U));

    /* Boca segun carita */
    if (m == 0U) /* Triste */
    {
      OLED_SetPixel((uint8_t)(x0 - 1U), (uint8_t)(cy + 2U));
      OLED_SetPixel(x0, (uint8_t)(cy + 1U));
      OLED_SetPixel((uint8_t)(x0 + 1U), (uint8_t)(cy + 2U));
    }
    else if (m == 1U) /* Feliz */
    {
      OLED_SetPixel((uint8_t)(x0 - 1U), (uint8_t)(cy + 1U));
      OLED_SetPixel(x0, (uint8_t)(cy + 2U));
      OLED_SetPixel((uint8_t)(x0 + 1U), (uint8_t)(cy + 1U));
    }
    else /* Enojado */
    {
      OLED_SetPixel((uint8_t)(x0 - 1U), (uint8_t)(cy + 2U));
      OLED_SetPixel(x0, (uint8_t)(cy + 2U));
      OLED_SetPixel((uint8_t)(x0 + 1U), (uint8_t)(cy + 2U));
      OLED_SetPixel((uint8_t)(x0 - 2U), (uint8_t)(cy - 2U));
      OLED_SetPixel((uint8_t)(x0 + 2U), (uint8_t)(cy - 2U));
    }
  }
}

static int8_t BMI2_HalRead(uint8_t reg_addr, uint8_t *reg_data, uint32_t len, void *intf_ptr)
{
  uint8_t dev_addr = (uint8_t)(*((uint8_t *)intf_ptr) << 1);
  HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c1, dev_addr, reg_addr,
                                          I2C_MEMADD_SIZE_8BIT, reg_data, (uint16_t)len, 50U);
  return (st == HAL_OK) ? BMI2_OK : BMI2_E_COM_FAIL;
}

static int8_t BMI2_HalWrite(uint8_t reg_addr, const uint8_t *reg_data, uint32_t len, void *intf_ptr)
{
  uint8_t dev_addr = (uint8_t)(*((uint8_t *)intf_ptr) << 1);
  HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c1, dev_addr, reg_addr,
                                           I2C_MEMADD_SIZE_8BIT, (uint8_t *)reg_data, (uint16_t)len, 50U);
  return (st == HAL_OK) ? BMI2_OK : BMI2_E_COM_FAIL;
}

static void BMI2_HalDelayUs(uint32_t period, void *intf_ptr)
{
  (void)intf_ptr;
  uint32_t ms = (period + 999U) / 1000U;
  if (ms == 0U) ms = 1U;
  osDelay(ms);
}

static uint8_t BMI270_InitClean(void)
{
  g_bmi_dev.intf = BMI2_I2C_INTF;
  g_bmi_dev.read = BMI2_HalRead;
  g_bmi_dev.write = BMI2_HalWrite;
  g_bmi_dev.delay_us = BMI2_HalDelayUs;
  g_bmi_dev.intf_ptr = &g_bmi_i2c_addr;
  g_bmi_dev.read_write_len = 32U;

  if (bmi270_init(&g_bmi_dev) != BMI2_OK) return 0U;

  uint8_t sens_list[1] = { BMI2_ACCEL };
  if (bmi270_sensor_enable(sens_list, 1U, &g_bmi_dev) != BMI2_OK) return 0U;

  struct bmi2_sens_config cfg = {0};
  cfg.type = BMI2_ACCEL;
  if (bmi270_get_sensor_config(&cfg, 1U, &g_bmi_dev) != BMI2_OK) return 0U;

  cfg.cfg.acc.odr = BMI2_ACC_ODR_100HZ;
  cfg.cfg.acc.range = BMI2_ACC_RANGE_2G;
  cfg.cfg.acc.bwp = BMI2_ACC_NORMAL_AVG4;
  cfg.cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;

  if (bmi270_set_sensor_config(&cfg, 1U, &g_bmi_dev) != BMI2_OK) return 0U;

  return 1U;
}

static void BMI270_UpdatePostureClean(void)
{
  struct bmi2_sens_data data = {0};
  if (bmi2_get_sensor_data(&data, &g_bmi_dev) != BMI2_OK) return;

  g_ax = data.acc.x;
  g_ay = data.acc.y;
  g_az = data.acc.z;

  float fx = (float)g_ax;
  float fy = (float)g_ay;
  float fz = (float)g_az;

  float acc_mag_g = sqrtf((fx * fx) + (fy * fy) + (fz * fz)) / 16384.0f;
  if (acc_mag_g < 0.85f || acc_mag_g > 1.15f) return;

  float tilt_x = atan2f(fx, sqrtf((fy * fy) + (fz * fz))) * 57.29578f;
  float tilt_y = atan2f(fy, sqrtf((fx * fx) + (fz * fz))) * 57.29578f;

  g_tilt_deg = (fabsf(tilt_x) > fabsf(tilt_y)) ? fabsf(tilt_x) : fabsf(tilt_y);

  static uint8_t cal_samples = 0U;
  static float sum_x = 0.0f;
  static float sum_y = 0.0f;

  if (!g_tilt_calibrated)
    {
      sum_x += tilt_x;
      sum_y += tilt_y;
      cal_samples++;
      if (cal_samples >= 15U)
      {
        g_tilt_x_ref = sum_x / (float)cal_samples;
        g_tilt_y_ref = sum_y / (float)cal_samples;
        g_tilt_calibrated = 1U;
      }
      g_posture_good = 1U;
      return;
    }

    float dx = fabsf(tilt_x - g_tilt_x_ref);
    float dy = fabsf(tilt_y - g_tilt_y_ref);
    float delta_tilt = (dx > dy) ? dx : dy;
    g_tilt_deg = delta_tilt;

    static uint8_t good_cnt = 0U;
    static uint8_t bad_cnt  = 0U;

    if (delta_tilt <= 22.0f)
    {
      if (good_cnt < 5U) good_cnt++;
      bad_cnt = 0U;
      if (good_cnt >= 3U) g_posture_good = 1U;
    }
    else
    {
      if (bad_cnt < 5U) bad_cnt++;
      good_cnt = 0U;
      if (bad_cnt >= 3U) g_posture_good = 0U;
    }
  }

static HAL_StatusTypeDef OLED_WriteCmd(uint8_t cmd)
{
  uint8_t pkt[2] = {0x00U, cmd};
  return HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR_HAL, pkt, 2U, 20U);
}

static uint8_t OLED_Init_SSD1306(void)
{
  if (HAL_I2C_IsDeviceReady(&hi2c1, OLED_I2C_ADDR_HAL, 3U, 20U) != HAL_OK)
  {
    return 0U;
  }

  const uint8_t init_cmds[] = {
    0xAEU,       /* Display OFF */
    0xD5U, 0x80U,/* Set display clock divide ratio */
    0xA8U, 0x3FU,/* Set multiplex ratio 1/64 */
    0xD3U, 0x00U,/* Set display offset = 0 */
    0x40U,       /* Set start line = 0 */
    0x8DU, 0x14U,/* Charge pump ON */
    0x20U, 0x00U,/* Horizontal addressing mode */
    0xA1U,       /* Segment remap */
    0xC8U,       /* COM scan direction remapped */
    0xDAU, 0x12U,/* COM pins hardware config */
    0x81U, 0xCFU,/* Contrast */
    0xD9U, 0xF1U,/* Pre-charge period */
    0xDBU, 0x40U,/* VCOMH deselect level */
    0xA4U,       /* Output follows RAM content */
    0xA6U,       /* Normal display (not inverted) */
    0xAFU        /* Display ON */
  };

  for (uint32_t i = 0U; i < sizeof(init_cmds); i++)
  {
    if (OLED_WriteCmd(init_cmds[i]) != HAL_OK)
    {
      return 0U;
    }
  }
  return 1U;
}

static void OLED_ClearBuffer(void)
{
  for (uint32_t i = 0U; i < sizeof(oled_fb); i++)
  {
    oled_fb[i] = 0U;
  }
}

static void OLED_UpdateDisplay(void)
{
  if (!oled_ready) return;

  /* Configurar ventana completa 128x64 */
  if (OLED_WriteCmd(0x21U) != HAL_OK) return;
  if (OLED_WriteCmd(0x00U) != HAL_OK) return;
  if (OLED_WriteCmd(127U) != HAL_OK) return;

  if (OLED_WriteCmd(0x22U) != HAL_OK) return;
  if (OLED_WriteCmd(0x00U) != HAL_OK) return;
  if (OLED_WriteCmd(7U)    != HAL_OK) return;

  /* Enviar en trozos para no saturar el bus I2C */
  for (uint8_t page = 0U; page < OLED_PAGES; page++)
  {
    uint8_t tx[1U + OLED_WIDTH];
    tx[0] = 0x40U; /* Control byte: data */
    for (uint8_t x = 0U; x < OLED_WIDTH; x++)
    {
      tx[1U + x] = oled_fb[page * OLED_WIDTH + x];
    }
    if (HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR_HAL, tx, sizeof(tx), 30U) != HAL_OK)
    {
      break;
    }
  }
}


/* USER CODE END Variables */
/* Definitions for Task_DSP */
osThreadId_t Task_DSPHandle;
const osThreadAttr_t Task_DSP_attributes = {
  .name = "Task_DSP",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityHigh,
};
/* Definitions for Task_OLED */
osThreadId_t Task_OLEDHandle;
const osThreadAttr_t Task_OLED_attributes = {
  .name = "Task_OLED",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartTask_DSP(void *argument);
void StartTask_OLED(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Task_DSP */
  Task_DSPHandle = osThreadNew(StartTask_DSP, NULL, &Task_DSP_attributes);

  /* creation of Task_OLED */
  Task_OLEDHandle = osThreadNew(StartTask_OLED, NULL, &Task_OLED_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartTask_DSP */
/**
  * @brief  Function implementing the Task_DSP thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartTask_DSP */
void StartTask_DSP(void *argument)
{
  /* USER CODE BEGIN StartTask_DSP */
  /* Infinite loop */

	#define MEASURE_SAMPLES 1000U   /* 4.0 s a 250 Hz */
	#define HOLD_SAMPLES    1250U   /* 5.0 s mostrando resultado antes de remedir */
	#define WIN_AC_SAMPLES  250U   /* 1.0 s para evaluar amplitud AC */
	#define MAX_BEATS_WIN   24U
	#define FINGER_ON_TH    2U    /* 2 ventanas de 1 s */
	#define FINGER_OFF_TH   2U   /* 2 ventanas de 1 s */

	#define FINGER_P2P_ON    90.0f  /* Ajustar segun g_ac_p2p sin dedo vs con dedo */
	#define FINGER_P2P_OFF 45.0f

	DSP_Start_Acquisition();

	Biquad_t hp_filter = {
	    .b0 =  0.9885134f,
	    .b1 = -1.9770268f,
	    .b2 =  0.9885134f,
	    .a1 = -1.9768950f,
	    .a2 =  0.9771586f,
	    .z1 = 0.0f, .z2 = 0.0f
	  };

	Biquad_t lp_filter = {
	    .b0 = 0.0029763f,
	    .b1 = 0.0059526f,
	    .b2 = 0.0029763f,
	    .a1 = -1.8404998f,
	    .a2 =  0.8524050f,
	    .z1 = 0.0f, .z2 = 0.0f
	  };

	  float prev_y = 0.0f;
	  float env_peak = 60.0f;
	  uint8_t rising = 0U;
	  uint8_t armed = 1U;

	  uint32_t sample_idx = 0U;
	  uint32_t last_beat_idx = 0U;
	  uint8_t has_last_beat = 0U;

	  uint16_t ac_cnt = 0U;
	  float y_min_1s =  1e9f;
	  float y_max_1s = -1e9f;

	  uint32_t win_samples = 0U;
	  uint32_t hold_samples = 0U;
	  uint32_t dt_sum_win = 0U;
	  uint32_t dt_count_win = 0U;
	  uint8_t state_measuring = 0U; /* 1 = midiendo 4s, 0 = mostrando promedio */

	  uint8_t has_finger = 0U;
	  uint16_t finger_on_cnt = 0U;
	  uint16_t finger_off_cnt = 0U;

	  g_measuring = 0U;
	  g_finger_detected = 0U;
	  g_bpm = 0U;

	  float dc_sum = 0.0f;
	  uint32_t dc_count = 0U;
	  for(;;)
{
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

	  const uint16_t *block = (const uint16_t *)dsp_active_block;
	  if (block != NULL)
	  {
		for (uint32_t i = 0U; i < 64U; i++)
		{
		  float x = (float)block[i];
		  dc_sum += x;
		  dc_count++;

		  if (dc_count >= 250U)
		  {
		      g_debug_dc = dc_sum / (float)dc_count;

		      dc_sum = 0.0f;
		      dc_count = 0U;
		  }
		  g_raw_adc = block[i];
		  sample_idx++;
		  g_debug_samples++;

		  float y_hp = Biquad_Process(&hp_filter, x);
		  float y    = Biquad_Process(&lp_filter, y_hp);

		  if (y < y_min_1s) y_min_1s = y;
		  if (y > y_max_1s) y_max_1s = y;
		  ac_cnt++;

		  if (ac_cnt >= WIN_AC_SAMPLES)
		  {
			float p2p = y_max_1s - y_min_1s;
			g_ac_p2p = p2p;

			float finger_threshold = has_finger
			                         ? FINGER_P2P_OFF
			                         : FINGER_P2P_ON;

			if (p2p >= finger_threshold)
			{
			  finger_on_cnt++;
			  finger_off_cnt = 0U;
			  if (!has_finger && (finger_on_cnt >= FINGER_ON_TH))
			  {
				has_finger = 1U;
				g_finger_detected = 1U;

				/* Inicia ventana limpia de 4 s al detectar dedo */
				win_samples = 0U;
				hold_samples = 0U;
				dt_sum_win = 0U;
				dt_count_win = 0U;
				has_last_beat = 0U;
				armed = 1U;
				rising = 0U;
				state_measuring = 1U;
				g_measuring = 1U;
			  }
			}
			else
			{
			  finger_off_cnt++;
			  finger_on_cnt = 0U;

			  if (has_finger && (finger_off_cnt >= FINGER_OFF_TH))
			  {
			      has_finger = 0U;
			      g_finger_detected = 0U;

			      // NUEVO: reiniciar la serie de IBI
			      g_ibi_ms = 0U;
			      g_ibi_session++;

			      state_measuring = 0U;
			      g_measuring = 0U;
			      win_samples = 0U;
			      dt_sum_win = 0U;
			      dt_count_win = 0U;
			      has_last_beat = 0U;
			  }
			}

			ac_cnt = 0U;
			y_min_1s =  1e9f;
			y_max_1s = -1e9f;
		  }

		  if (!has_finger)
		  {
			prev_y = y;
			continue;
		  }

		  env_peak *= 0.9985f;
		  if (env_peak < 25.0f)
		  {
			env_peak = 25.0f;
		  }

		  float trig_thresh  = 0.55f * env_peak;
		  float reset_thresh = 0.20f * env_peak;

		  g_debug_env = env_peak;
		  g_debug_trig = trig_thresh;
		  g_debug_reset = reset_thresh;

		  if (y > prev_y)
		  {
			rising = 1U;
		  }
		  else if (rising && (y < prev_y))
		  {
			if (armed && (prev_y >= trig_thresh))
            {
              g_debug_peaks++;
              uint32_t dt = sample_idx - last_beat_idx;
              uint8_t accept_reference = 1U;
              if (has_last_beat)
              {
                g_debug_dt = dt;
                if (dt < 83U)
                {
                  g_debug_rejected++;
                  accept_reference = 0U;
                }
                else if (dt > 375U)
                {
                  g_debug_rejected++;
                  g_ibi_ms = 0U;
                  g_ibi_session++;
                  dt_sum_win = 0U;
                  dt_count_win = 0U;
                }
                else
                {
                  uint32_t ibi_ms = (uint32_t)(1000.0f * (float)dt / DSP_FS_HZ + 0.5f);
                  g_ibi_buffer[g_ibi_count % IBI_BUFFER_SIZE] = ibi_ms;
                  g_ibi_ms = ibi_ms;
                  g_ibi_count++;
                  if (state_measuring && dt_count_win < MAX_BEATS_WIN)
                  {
                    dt_sum_win += dt;
                    dt_count_win++;
                  }
                }
              }
              if (accept_reference)
              {
                env_peak = (prev_y > env_peak) ? (0.7f * env_peak + 0.3f * prev_y)
                                               : (0.85f * env_peak + 0.15f * prev_y);
                last_beat_idx = sample_idx;
                has_last_beat = 1U;
              }
              armed = 0U;
            }
            rising = 0U;
		  }

		  if (y < reset_thresh)
		  {
		      armed = 1U;
		  }

		  g_debug_armed = armed;
		  g_debug_rising = rising;

		  prev_y = y;

		  if (state_measuring)
		  {
			win_samples++;
			if (win_samples >= MEASURE_SAMPLES)
			{
			  if (dt_count_win > 0U)
			  {
				float mean_dt = (float)dt_sum_win / (float)dt_count_win;
				g_bpm = (uint16_t)(((60.0f * DSP_FS_HZ) / mean_dt) + 0.5f);
			  }

			  state_measuring = 0U;
			  g_measuring = 0U;
			  hold_samples = 0U;
			}
		  }
		  else
		  {
			hold_samples++;
			if (hold_samples >= HOLD_SAMPLES)
			{
			  win_samples = 0U;
			  dt_sum_win = 0U;
			  dt_count_win = 0U;
			  state_measuring = 1U;
			  g_measuring = 1U;
			}
		  }
		}

		g_ppg_filtered = prev_y;
	  }
	}
  /* USER CODE END StartTask_DSP */
}

/* USER CODE BEGIN Header_StartTask_OLED */
/**
* @brief Function implementing the Task_OLED thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTask_OLED */
void StartTask_OLED(void *argument)
{
  /* USER CODE BEGIN StartTask_OLED */
  /* Infinite loop */

	const uint8_t wave_w = 80U;
	  static uint8_t small_wave[80U];

	  for (uint8_t x = 0U; x < wave_w; x++)
	  {
	    small_wave[x] = 52U;
	  }

	  oled_ready = OLED_Init_SSD1306();
	  g_bmi270_ready = BMI270_InitClean();
	  char time_str[9] = "00:00:00";
	  char measure_str[10];
	  uint8_t tick = 0U;

	  for(;;)
	  {
	    tick++;


	    /* Desplazar senal chiquita en y=[43..61], centrada en y=52 */
	    for (uint8_t x = 0U; x < (wave_w - 1U); x++)
	    {
	      small_wave[x] = small_wave[x + 1U];
	    }

	    float norm = g_ppg_filtered / 250.0f;
	    if (norm > 1.0f)  norm = 1.0f;
	    if (norm < -1.0f) norm = -1.0f;

	    int32_t y_val = 52 - (int32_t)(norm * 8.0f);
	    if (y_val < 43) y_val = 43;
	    if (y_val > 61) y_val = 61;
	    small_wave[wave_w - 1U] = (uint8_t)y_val;

	    if (!oled_ready)
	    {
	      oled_ready = OLED_Init_SSD1306();
	    }
	    if (!g_bmi270_ready && ((tick % 25U) == 0U))
		{
		  g_bmi270_ready = BMI270_InitClean();
		}

		if (g_bmi270_ready)
		{
		  BMI270_UpdatePostureClean();
		}

	    if (oled_ready)
	    {
	      OLED_GetTimeHHMM(time_str);
	      OLED_ClearBuffer();

	      /* 1. Arriba a la izquierda: hora */
	      OLED_DrawText1x(time_str, 2U, 1U);

	      if (!g_bmi270_ready)
	      {
	       OLED_DrawText1x("POST:--", 2U, 11U);
	      }
	      else
	      {
	      OLED_DrawText1x(g_posture_good ? "POST:BUENA" : "POST:MALA" , 2U, 11U);
	      }

	      /* 3. "MIDIENDO" o "SIN DEDO" (o "BPM:XX" al terminar ventana) */
	      if (!g_finger_detected)
	      {
	        OLED_DrawText1x("SIN DEDO", 2U, 21U);
	      }
	      else if (g_measuring)
	      {
	        OLED_DrawText1x("MIDIENDO", 2U, 21U);
	      }
	      else
	      {
	        measure_str[0] = 'B';
	        measure_str[1] = 'P';
	        measure_str[2] = 'M';
	        measure_str[3] = ':';
	        measure_str[4] = (g_bpm >= 100U) ? (char)('0' + ((g_bpm / 100U) % 10U)) : ' ';
	        measure_str[5] = (g_bpm >= 10U)  ? (char)('0' + ((g_bpm / 10U)  % 10U)) : '0';
	        measure_str[6] = (char)('0' + (g_bpm % 10U));
	        measure_str[7] = '\0';
	        OLED_DrawText1x(measure_str, 2U, 21U);
	      }

	      int8_t mood = Predict_Mood(g_bpm, g_posture_good, g_finger_detected);
			if (mood < 0)
			{
			  OLED_DrawText1x("ANIMO:--", 2U, 31U);
			}
			else if (mood == 0)
			{
			  OLED_DrawText1x("ANIMO:TRIS", 2U, 31U);
			}
			else if (mood == 1)
			{
			  OLED_DrawText1x("ANIMO:FELIZ", 2U, 31U);
			}
			else
			{
			  OLED_DrawText1x("ANIMO:ENOJ", 2U, 31U);
			}

			OLED_DrawMoodFaces(mood);

	      /* Divisor vertical entre zona izquierda y columna derecha */
	      for (uint8_t y = 0U; y < OLED_HEIGHT; y++)
	      {
	        OLED_SetPixel(83U, y);
	      }

	      /* 6. Lado derecho: "EST" arriba centrado, emoji estado al medio, 3 caritas abajo */
	      OLED_DrawText1x("EST", 96U, 1U);
	      OLED_DrawStatusIcon((uint8_t)(g_finger_detected && g_measuring), (uint8_t)((tick >> 2) & 1U));
	      OLED_DrawMoodFaces(-1); /* -1 = las 3 apagadas por ahora */

	      /* 5. Senal chiquita del pulso abajo a la izquierda */
	      for (uint8_t x = 0U; x < wave_w; x++)
	      {
	        uint8_t px = (uint8_t)(2U + x);
	        OLED_SetPixel(px, small_wave[x]);
	        if (x > 0U)
	        {
	          uint8_t y0 = small_wave[x - 1U];
	          uint8_t y1 = small_wave[x];
	          uint8_t start_y = (y0 < y1) ? y0 : y1;
	          uint8_t end_y   = (y0 > y1) ? y0 : y1;
	          for (uint8_t yy = start_y; yy <= end_y; yy++)
	          {
	            OLED_SetPixel(px, yy);
	          }
	        }
	      }

	      OLED_UpdateDisplay();
	    }

	    osDelay(40);
	  }


  /* USER CODE END StartTask_OLED */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
