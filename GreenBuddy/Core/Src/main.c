/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Greenhouse Monitor with Alerts & Credits
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "fonts.h"
#include "ssd1306.h"
#include "stdio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
    STATE_HOME = 0,
    STATE_MENU,
    STATE_TEMP,
    STATE_HUM,
    STATE_SOIL,
    STATE_DIST,
    STATE_CREDITS // New hidden state
} SystemState;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

// --- LED PIN ---
#define ALERT_LED_PORT  GPIOA
#define ALERT_LED_PIN   GPIO_PIN_11

// --- THRESHOLD SETTINGS ---
#define TEMP_HIGH_LIMIT  31  // > 27C = Hot
#define TEMP_LOW_LIMIT   18  // < 18C = Cold
#define HUM_HIGH_LIMIT   81  // > 72% = High Hum
#define HUM_LOW_LIMIT    40  // < 40% = Low Hum

// ADC: 0(Wet) to 4095(Dry) usually
#define NUM_SAMPLES 100
#define SOIL_DRY_LIMIT   4100 // > 3000 = Dry
#define SOIL_WET_LIMIT   1500 // < 1500 = Wet
#define DIST_DANGER_CM   20   // < 20cm = Intruder

// --- KEYPAD PINS ---
// Rows (Outputs) -> PB12 - PB15
#define ROW_PORT GPIOB
#define R1_PIN GPIO_PIN_12
#define R2_PIN GPIO_PIN_13
#define R3_PIN GPIO_PIN_14
#define R4_PIN GPIO_PIN_15

// Cols (Inputs) -> PA0 - PA3
#define COL_PORT GPIOA
#define C1_PIN GPIO_PIN_0
#define C2_PIN GPIO_PIN_1
#define C3_PIN GPIO_PIN_2
#define C4_PIN GPIO_PIN_3

// --- SENSOR PINS ---
#define TRIG_PIN GPIO_PIN_9
#define TRIG_PORT GPIOA
#define ECHO_PIN GPIO_PIN_8
#define ECHO_PORT GPIOA
#define DHT11_PORT GPIOB
#define DHT11_PIN GPIO_PIN_9
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim1;

/* USER CODE BEGIN PV */
// Sensor Data Globals
uint32_t soilValue = 0;
uint32_t distValue = 0;
// DHT11 Raw Data
uint8_t RHI, RHD, TCI, TCD, SUM;
uint32_t pMillis, cMillis;

// System Globals
SystemState currentState = STATE_HOME;
uint32_t lastSensorUpdate = 0;
char keyPressed = 0;
char buf[32];
char msgBuf[16];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM1_Init(void);
/* USER CODE BEGIN PFP */
void microDelay(uint16_t delay);
uint8_t DHT11_Start(void);
uint8_t DHT11_Read(void);
uint32_t HCSR04_Read(void);
char Keypad_Read(void);
void Update_All_Sensors(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// --- DELAY HELPER ---
void microDelay(uint16_t delay) {
  __HAL_TIM_SET_COUNTER(&htim1, 0);
  while (__HAL_TIM_GET_COUNTER(&htim1) < delay);
}

// --- SENSOR FUNCTIONS ---
uint8_t DHT11_Start(void) {
  uint8_t Response = 0;
  GPIO_InitTypeDef GPIO_InitStructPrivate = {0};
  GPIO_InitStructPrivate.Pin = DHT11_PIN;
  GPIO_InitStructPrivate.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStructPrivate.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStructPrivate.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStructPrivate); 
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, 0);   
  HAL_Delay(20);   
  HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, 1);   
  microDelay(30);   
  GPIO_InitStructPrivate.Mode = GPIO_MODE_INPUT;
  GPIO_InitStructPrivate.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStructPrivate); 
  microDelay(40);
  if (!(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN))) {
    microDelay(80);
    if ((HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN))) Response = 1;
  }
  pMillis = HAL_GetTick();
  cMillis = HAL_GetTick();
  while ((HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis) {
    cMillis = HAL_GetTick();
  }
  return Response;
}

uint8_t DHT11_Read(void) {
  uint8_t a, b = 0;
  for (a = 0; a < 8; a++) {
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while (!(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis) {
      cMillis = HAL_GetTick();
    }
    microDelay(40);
    if (!(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)))
      b &= ~(1 << (7 - a));
    else
      b |= (1 << (7 - a));
    pMillis = HAL_GetTick();
    cMillis = HAL_GetTick();
    while ((HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN)) && pMillis + 2 > cMillis) {
      cMillis = HAL_GetTick();
    }
  }
  return b;
}

uint32_t HCSR04_Read(void) {
  uint32_t time;
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);
  microDelay(2);
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_SET);
  microDelay(10);
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);
  while (HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == GPIO_PIN_RESET);
  __HAL_TIM_SET_COUNTER(&htim1, 0);
  while (HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == GPIO_PIN_SET);
  time = __HAL_TIM_GET_COUNTER(&htim1);
  return (time * 0.034) / 2;
}

char Keypad_Read(void) {
    HAL_GPIO_WritePin(ROW_PORT, R1_PIN | R2_PIN | R3_PIN | R4_PIN, GPIO_PIN_SET);

    HAL_GPIO_WritePin(ROW_PORT, R1_PIN, GPIO_PIN_RESET); 
    if (!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))); return '1'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))); return '2'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))); return '3'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))); return 'A'; }
    HAL_GPIO_WritePin(ROW_PORT, R1_PIN, GPIO_PIN_SET);   

    HAL_GPIO_WritePin(ROW_PORT, R2_PIN, GPIO_PIN_RESET);
    if (!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))); return '4'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))); return '5'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))); return '6'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))); return 'B'; }
    HAL_GPIO_WritePin(ROW_PORT, R2_PIN, GPIO_PIN_SET);

    HAL_GPIO_WritePin(ROW_PORT, R3_PIN, GPIO_PIN_RESET);
    if (!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))); return '7'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))); return '8'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))); return '9'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))); return 'C'; }
    HAL_GPIO_WritePin(ROW_PORT, R3_PIN, GPIO_PIN_SET);

    HAL_GPIO_WritePin(ROW_PORT, R4_PIN, GPIO_PIN_RESET);
    if (!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C1_PIN))); return '*'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C2_PIN))); return '0'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C3_PIN))); return '#'; }
    if (!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))) { while(!(HAL_GPIO_ReadPin(COL_PORT, C4_PIN))); return 'D'; }
    HAL_GPIO_WritePin(ROW_PORT, R4_PIN, GPIO_PIN_SET);

    return 0;
}

static uint8_t adc_started = 0;

void Update_All_Sensors(void) {
    
    // 1. DHT11 (Temperature and Humidity)
    if (DHT11_Start()) {
        RHI = DHT11_Read(); RHD = DHT11_Read();
        TCI = DHT11_Read(); TCD = DHT11_Read();
        SUM = DHT11_Read();
    }
    
    // 2. Soil Moisture (ADC)
    // Start the ADC only on the very first call
    if (adc_started == 0) {
        HAL_ADC_Start(&hadc1);
        adc_started = 1;
    }
    
    // Wait for the continuous conversion to complete, then read the value.
    // HAL_ADC_PollForConversion is safe here even in continuous mode.
    uint32_t adc_sum = 0;
		uint32_t sample = 0;

		for(int i = 0; i < NUM_SAMPLES; i++) {
				// 1. Wait for conversion (assuming continuous mode is running)
				if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK)
				{
						sample = HAL_ADC_GetValue(&hadc1);
						adc_sum += sample;
				}
				// Small delay to ensure the ADC has time for the next sample if needed
				// microDelay(1); 
		}
		// Calculate the final average value
		soilValue = adc_sum / NUM_SAMPLES;
    
    // NOTE: HAL_ADC_Stop(&hadc1) is intentionally removed to keep 
    // Continuous Conversion Mode active, as configured in CubeMX.

    // 3. Ultrasonic (Distance)
    distValue = HCSR04_Read();
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */
  HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);
  HAL_TIM_Base_Start(&htim1);
  SSD1306_Init();
  SSD1306_Clear();
  
  Update_All_Sensors();
  lastSensorUpdate = HAL_GetTick();
  /* USER CODE END 2 */
	SSD1306_GotoXY(8, 10); SSD1306_Puts("Welcome to", &Font_11x18, 1);
	SSD1306_GotoXY(0, 28); SSD1306_Puts("Green Buddy", &Font_11x18, 1);
	SSD1306_GotoXY(23, 50); SSD1306_Puts("By Group #3", &Font_7x10, 1);
	SSD1306_UpdateScreen();
	HAL_Delay(2000);
	SSD1306_Clear();
  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    // --- 1. Background Sensor Update (Every 2s) ---
    if (HAL_GetTick() - lastSensorUpdate > 2000) {
        Update_All_Sensors();
        lastSensorUpdate = HAL_GetTick();
        if(currentState == STATE_HOME) SSD1306_Clear(); 
    }

    // --- 2. Keypad Navigation ---
    keyPressed = Keypad_Read();
    
    // Global Commands
    if (keyPressed == '0') { currentState = STATE_HOME; SSD1306_Clear(); }
    if (keyPressed == '#') { currentState = STATE_MENU; SSD1306_Clear(); }
    if (keyPressed == '*') { currentState = STATE_CREDITS; SSD1306_Clear(); }
    
    // Menu Selection
    if (currentState == STATE_MENU) {
        if (keyPressed == '1') { currentState = STATE_TEMP; SSD1306_Clear(); }
        if (keyPressed == '2') { currentState = STATE_HUM;  SSD1306_Clear(); }
        if (keyPressed == '3') { currentState = STATE_SOIL; SSD1306_Clear(); }
        if (keyPressed == '4') { currentState = STATE_DIST; SSD1306_Clear(); }
    }

    // --- 3. Display State Machine ---
    switch (currentState)
    {
    case STATE_HOME:
        // Priority Based Alert System
        SSD1306_GotoXY(0, 0); 
        uint32_t alert_led = 0;
        // 1. Check Intruder (Highest Priority)
        if (distValue < DIST_DANGER_CM) {
             SSD1306_Puts("! ALERT !", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); 
             SSD1306_Puts("INTRUDER", &Font_11x18, 1);
						 alert_led = 1;
        }
        // 2. Check Temperature
        else if (TCI > TEMP_HIGH_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("HIGH TEMP", &Font_11x18, 1);
						 alert_led = 1;
        }
        else if (TCI < TEMP_LOW_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("LOW TEMP", &Font_11x18, 1);
						 alert_led = 1;
        }
        // 3. Check Humidity
        else if (RHI > HUM_HIGH_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("HIGH HUMID", &Font_11x18, 1);
						 alert_led = 1;
        }
        else if (RHI < HUM_LOW_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("LOW HUMID", &Font_11x18, 1);
						 alert_led = 1;
        }
        // 4. Check Soil
        else if (soilValue > SOIL_DRY_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("SOIL DRY", &Font_11x18, 1);
						 alert_led = 1;
        }
        else if (soilValue < SOIL_WET_LIMIT) {
             SSD1306_Puts("WARNING:", &Font_11x18, 1);
             SSD1306_GotoXY(10, 25); SSD1306_Puts("SOIL WET", &Font_11x18, 1);
						 alert_led = 1;
        }
        // 5. All Good
        else {
						 SSD1306_GotoXY(20, 0); 
						 SSD1306_Puts("Green Buddy", &Font_7x10, 1);
             SSD1306_GotoXY(5, 15); 
             SSD1306_Puts("GREENHOUSE", &Font_11x18, 1);
             SSD1306_GotoXY(35, 35); 
             SSD1306_Puts("SAFE", &Font_11x18, 1);
        }
				
				// --- LED CONTROL using PA11 ---
        if (alert_led) {
            // Turn LED ON (Set pin HIGH)
            HAL_GPIO_WritePin(ALERT_LED_PORT, ALERT_LED_PIN, GPIO_PIN_SET);			
        } else {
            // Turn LED OFF (Set pin LOW)
            HAL_GPIO_WritePin(ALERT_LED_PORT, ALERT_LED_PIN, GPIO_PIN_RESET); 
        }
        
        // Footer
        SSD1306_GotoXY(0, 53); 
        SSD1306_Puts("#: Menu", &Font_7x10, 1);
        break;

    case STATE_MENU:
        SSD1306_GotoXY(0, 0);  SSD1306_Puts("1. Temp Check", &Font_7x10, 1);
        SSD1306_GotoXY(0, 12); SSD1306_Puts("2. Hum Check", &Font_7x10, 1);
        SSD1306_GotoXY(0, 24); SSD1306_Puts("3. Soil Check", &Font_7x10, 1);
        SSD1306_GotoXY(0, 36); SSD1306_Puts("4. Dist Check", &Font_7x10, 1);
        SSD1306_GotoXY(0, 53); SSD1306_Puts("0: Home", &Font_7x10, 1);
        break;

    case STATE_TEMP:
        SSD1306_GotoXY(0, 0); SSD1306_Puts("TEMPERATURE", &Font_7x10, 1);
        
        // Decimal Display
        sprintf(buf, "%d.%d C", TCI, TCD);
        SSD1306_GotoXY(30, 15); SSD1306_Puts(buf, &Font_11x18, 1);
        
        if (TCI > TEMP_HIGH_LIMIT)
					sprintf(msgBuf, "High Temp");
        else if (TCI < TEMP_LOW_LIMIT)
					sprintf(msgBuf, "Low Temp ");
        else 
					sprintf(msgBuf, "Normal   ");
        
        SSD1306_GotoXY(20, 35); SSD1306_Puts(msgBuf, &Font_7x10, 1);
        SSD1306_GotoXY(0, 53); SSD1306_Puts("0: Home  #: Menu", &Font_7x10, 1);
        break;

    case STATE_HUM:
        SSD1306_GotoXY(0, 0); SSD1306_Puts("HUMIDITY", &Font_7x10, 1);
        sprintf(buf, "%d.%d %%", RHI, RHD);
        SSD1306_GotoXY(30, 15); SSD1306_Puts(buf, &Font_11x18, 1);
        
        if (RHI > HUM_HIGH_LIMIT) 
					sprintf(msgBuf, "High Hum");
        else if (RHI < HUM_LOW_LIMIT) 
					sprintf(msgBuf, "Low Hum ");
        else 
					sprintf(msgBuf, "Normal  ");
        
        SSD1306_GotoXY(20, 35); SSD1306_Puts(msgBuf, &Font_7x10, 1);
        SSD1306_GotoXY(0, 53); SSD1306_Puts("0: Home  #: Menu", &Font_7x10, 1);
        break;

    case STATE_SOIL:
        SSD1306_GotoXY(0, 0); SSD1306_Puts("SOIL MOISTURE", &Font_7x10, 1);
        sprintf(buf, "%lu", soilValue);
        SSD1306_GotoXY(35, 15); SSD1306_Puts(buf, &Font_11x18, 1);
        
        if (soilValue > SOIL_DRY_LIMIT) 
					sprintf(msgBuf, "Soil Dry   ");
        else if (soilValue < SOIL_WET_LIMIT) 
					sprintf(msgBuf, "Soil Wet   ");
        else 
					sprintf(msgBuf, "Soil Normal");
        
        SSD1306_GotoXY(20, 35); SSD1306_Puts(msgBuf, &Font_7x10, 1);
        SSD1306_GotoXY(0, 53); SSD1306_Puts("0: Home  #: Menu", &Font_7x10, 1);
        break;

    case STATE_DIST:
        SSD1306_GotoXY(0, 0); SSD1306_Puts("DISTANCE", &Font_7x10, 1);
        sprintf(buf, "%lu cm         ", distValue);
        SSD1306_GotoXY(35, 15); SSD1306_Puts(buf, &Font_11x18, 1);
        
        if (distValue < DIST_DANGER_CM) 
					sprintf(msgBuf, "Intruder!");
        else 
					sprintf(msgBuf, "Clear    ");
        
        SSD1306_GotoXY(25, 35); SSD1306_Puts(msgBuf, &Font_7x10, 1);
        SSD1306_GotoXY(0, 53); SSD1306_Puts("0: Home  #: Menu", &Font_7x10, 1);
        break;
        
    case STATE_CREDITS:
        // Group #03 Info (Hidden State)
        SSD1306_GotoXY(0, 0);  SSD1306_Puts("Group #03", &Font_7x10, 1);
        SSD1306_GotoXY(0, 12); SSD1306_Puts("Ataur Rahman Ahad", &Font_7x10, 1);
        SSD1306_GotoXY(0, 24); SSD1306_Puts("Omor Faruq", &Font_7x10, 1);
        SSD1306_GotoXY(0, 36); SSD1306_Puts("Wahidul Islam Ziad", &Font_7x10, 1);
        SSD1306_GotoXY(0, 48); SSD1306_Puts("Rifat Hossain Khan", &Font_7x10, 1);
        break;
    }

    SSD1306_UpdateScreen();
    HAL_Delay(50);
  }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */


/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_7;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 71;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15
                          |GPIO_PIN_9, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_9|GPIO_PIN_11, GPIO_PIN_RESET);

  /*Configure GPIO pins : PA0 PA1 PA2 PA3 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB12 PB13 PB14 PB15
                           PB9 */
  GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15
                          |GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PA8 */
  GPIO_InitStruct.Pin = GPIO_PIN_8;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PA9 PA11 */
  GPIO_InitStruct.Pin = GPIO_PIN_9|GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
