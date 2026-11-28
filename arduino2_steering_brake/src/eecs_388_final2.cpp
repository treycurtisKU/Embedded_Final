/******************************************************************************
 *   Header Includes
 *******************************************************************************/
#include <Arduino.h>
#include <stdint.h>
#include <stdio.h>

#include "eecs_388_lib.h"

/******************************************************************************
 *   Constant definitions
 *******************************************************************************/

// Straight forward GPIO+LED naming scheme:
#define RED_13 GPIO_13
#define GREEN_12 GPIO_12
#define BLUE_11 GPIO_11
// Same scheme for our custom blinkers
#define LEFT_9 GPIO_9
#define RIGHT_10 GPIO_10

// Store which blinker should be blinking. 0 is neither.
volatile uint8_t which_blinker = 0;

// Snippet from Lab 9 eecs_388_interrupts.cpp lines 4-6
// ADAPTED: Start interrupt counter at zero and red flashing as off.
volatile uint8_t interrupt_count = 0;
volatile uint8_t led_state = OFF;
volatile uint8_t blinker_state = OFF;
// End snippet from Lab 9 eecs_388_interrupts.cpp lines 4-6

// Breaking distances
#define no_break 0     // distance >200 cm (green)
#define slight_break 1 // 100 < distance <= 200 cm (yellow)
#define hard_break 2   // 60 < distance <= 100cm (red)
#define max_break 3    // distance <= 60cm (flash red)
// Start off in no brake
volatile uint8_t braking_state = no_break;
// Share distance received and status with the UART ISR
volatile uint16_t received_distance = 0;
volatile uint8_t distance_ready = 0;

/*ServoMotor constants*/
#define SERVO_PULSE_MAX (2400) /* 2400 us */
#define SERVO_PULSE_MIN (544)  /* 544 us */
#define SERVO_PERIOD (20000)   /* 20000 us (20ms) */
#define MIN_ANGLE (0)          /* degrees */
#define MAX_ANGLE (180)        /* degrees */

// Servo pulse durations. To be shared with timer ISR (microseconds)
volatile uint16_t servo_high_time = SERVO_PULSE_MIN;
volatile uint16_t servo_low_time = SERVO_PERIOD - SERVO_PULSE_MIN;
uint8_t servo_status = 0; // 0 = GPIO 6 LOW, 1 = GPIO 6 HIGH
uint16_t servo_active_low_time = SERVO_PERIOD - SERVO_PULSE_MIN;

// Task 4. Steering angles, to loop in this order.
const int angle_values[] = {10, 25, 75, 45, 100, 40, 125, 15, 150, 50, 170};
const uint8_t angle_count = 11;
uint8_t angle_indexer = 0; // Track which angle we're iterating on
unsigned long lastAngleChange = 0;
const unsigned long angle_interval = 1000; // holy each angle for one second

/******************************************************************************
 *   Local function prototypes
 *******************************************************************************/
static void auto_brake();
static void steering(int pos);

/******************************************************************************
 *   Function: auto_brake() - Auto Brake
 *      Pre condition:
 *          None
 *      Post condition:
 *          Checks the LiDAR distance and configures LEDs
 *******************************************************************************/
static void auto_brake()
{
  // Task-2:
  // Your code goes here (Use Lab 2 & 4 for reference)
  // Check the project document to understand the task

  uint16_t dist = 0;

  disable_interrupt();

  if (distance_ready == 0)
  {
    enable_interrupt();
    return; // If the distance is not yet ready, stop here and start auto_brake() again to wait
  }

  dist = received_distance;
  distance_ready = 0;

  enable_interrupt();
  // End snippet from this project eecs_388_final2.cpp

  // Snippet from Lab 4 tfmini.cpp lines 83-106 (ADAPTED: New values for parameters, and new LED states)
  if (dist <= 60)
  {
    // Breaking state
    braking_state = max_break;
  }
  if (dist > 60 && dist <= 100)
  {
    braking_state = hard_break;
  }
  if (dist > 100 && dist <= 200)
  {
    braking_state = slight_break;
  }
  if (dist > 200)
  {
    braking_state = no_break;
  }
  // End snippet from Lab 4 tfmini.cpp lines 83-106
}

/******************************************************************************
 *   Function: steering() - Steering
 *      Pre condition:
 *          None
 *      Post condition:
 *          Control the servomotor with GPIO_6
 *******************************************************************************/
static void steering(int pos)
{
  // Task-4:
  // Your code goes here (Use Lab 05 for reference)
  // Check the project document to understand the task

  // If pos is above 180 degrees, snap it back to 180. If below 0 degrees, snap back to 0 degrees.
  pos = constrain(pos, MIN_ANGLE, MAX_ANGLE);

  // Snippet from Lab 5 eecs_388_pwm.cpp line 123-124
  // ADAPTED: Change from 30 to 5 degree increments, and lower the time per step from 309
  int32_t high_time = SERVO_PULSE_MIN + ((pos / 5) * 51.56);
  int32_t low_time = SERVO_PERIOD - high_time;
  // End snippet from Lab 5 eecs_388_pwm.cpp line 123-124

  // Share calculations outside this function without interrupt
  disable_interrupt();
  servo_high_time = high_time;
  servo_low_time = low_time;
  enable_interrupt();

  if (pos < MAX_ANGLE / 3)
    which_blinker = LEFT_9;
  // Left blinker on if in bottom third of steering angles
  else if (pos > 2 * MAX_ANGLE / 3)
    which_blinker = RIGHT_10;
  // Right blinker on if in top third of steering angles
  else
    which_blinker = 0;
  // No blinker if in middle third
}

// Snippet from Lab 9 eecs_388_lib.c lines 314-326
// ADAPTED: Configure Timer2 for 1 ms interrupts instead of Timer1.
void enable_led_timer_interrupt(void)
{
  TCCR2B = 0; // stop timer 2 while configing it

  // Task 2.3

  // In TCCR1B: Setup CTC mode, set the prescaler you will use with set_cycles() compare value
  TCCR2A = (1 << WGM21);  // timer2 in ctc mode. resetafter ocr2a match
  TCNT2 = 0;              // Start the counter at zero
  OCR2A = 249;            // 16MHz/64. 250 ticks for a 1ms period
  TIFR2 = (1 << OCF2A);   // Clear any pending Timer2 compare A interrupt before enabling it.
  TIMSK2 = (1 << OCIE2A); // Enable timer2. Compare A interrupts
  TCCR2B = (1 << CS22);   // Start timer2 with prescaler 64
}
// End snippet from Lab 9 eecs_388_lib.c lines 314-326

/******************************************************************************
 *   Function: setup() - Initializes the Arduino System
 *      Pre condition:
 *          Hardware must be properly connected (BMP180 sensors, etc.)
 *      Post condition:
 *          Runs initialization calls one time on power up
 *          UART is initialized for ser_printf()
 *          I2C is initialized for communication with BMP180
 *          calib_data is filled with calibration data from BMP180
 *******************************************************************************/
void setup()
{
  uart_init(); // Initialize UART for serial output

  // Setup Auto-break LEDs for Distance
  gpio_mode(GPIO_13, GPIO_OUTPUT); // RED
  gpio_mode(GPIO_12, GPIO_OUTPUT); // GREEN
  gpio_mode(GPIO_11, GPIO_OUTPUT); // BLUE

  // Task 5: Right and left yellow blinkers
  gpio_mode(GPIO_9, GPIO_OUTPUT);  // Left blinker
  gpio_mode(GPIO_10, GPIO_OUTPUT); // Right blinker

  // Setup GPIO_6 for PWM output
  gpio_mode(GPIO_6, GPIO_OUTPUT);

  steering(angle_values[0]);
  lastAngleChange = millis();
  // Snippet from Lab 9 eecs_388_interrupts.cpp lines 20-24
  // ADAPTED: Configure Timer2 for 1 ms interrupts; count 50 ticks between brake toggles.
  disable_interrupt();
  enable_led_timer_interrupt();

  gpio_write(GPIO_6, OFF); // Start the servo signal low before pulses
  servo_status = 0;
  enable_timer_interrupt();
  set_cycles((servo_low_time / 4) - 1); // First interrupt starts high pulse
  TIFR1 = (1 << OCF1A);                 // Clear Timer1 compare A interrupt before enabling more

  enable_interrupt();
  // Disable interrupts while configuring the timer.
  // End snippet from Lab 9 eecs_388_interrupts.cpp lines 20-24

  ser_printf("System Initialized");
}

/******************************************************************************
 *   Function: loop() - Main execution loop
 *      Pre condition:
 *          setup() has been executed and system is initialized
 *      Post condition:
 *          Performs a single iteration of the system's function
 *          Repeates indefinetely unless the board is reset or powered off
 *******************************************************************************/
void loop()
{
  //  Task-4:
  // pasted and adapted from final1.cpp. Advance thru different steering angles. One per second
  unsigned long currentTime = millis(); // reads current time

  if (currentTime - lastAngleChange >= angle_interval) // check if 1 second has passed
  {
    lastAngleChange = currentTime;
    // advance to the next angle in the array. loop to start if at the end
    angle_indexer = angle_indexer + 1;
    if (angle_indexer >= angle_count)
    {
      angle_indexer = 0;
    }

    steering(angle_values[angle_indexer]);
  }
  // Tasks 2 and 3. Recieve distance from first arduino and update brake LEDs
  auto_brake();
}

// Snippet from Lab 9 eecs_388_interrupts.cpp lines 30, 49-65, 76
// ADAPTED: Only need to toggle red, removed green logic
ISR(TIMER2_COMPA_vect) // Timer2 will control all brake LED states, including flashing red
{
    // Task 5: Minor quality improvement to blinkers noticing when to update initially
    // Before this, they could take anywhere from 1 to 500ms to notice steering angle is within
    // 'change who's blinking' range. Now they respond in 1ms everytime.
    static uint8_t previous_blinker = 0;

    if (which_blinker == 0)
    {
      previous_blinker = 0;
      gpio_write(LEFT_9, OFF);
      gpio_write(RIGHT_10, OFF);
    }
    else if (which_blinker == LEFT_9 && previous_blinker != LEFT_9)
    {
      previous_blinker = LEFT_9;
      gpio_write(LEFT_9, ON);
      gpio_write(RIGHT_10, OFF);
      blinker_state = ON;
    }   
    else if (which_blinker == RIGHT_10 && previous_blinker != RIGHT_10)
    {
      previous_blinker = RIGHT_10;
      gpio_write(LEFT_9, OFF);
      gpio_write(RIGHT_10, ON);
      blinker_state = ON;
    }

  // Snippet from Lab 9 eecs_388_interrupts.cpp lines 32-36
  // ADAPTED: Use Timer2 and count 50 one-millisecond ticks; toggle only red.
  interrupt_count = interrupt_count + 1;
  // Task 3.2 - Write code to blink the red LED every 100ms for 1 second.  Then
  if (interrupt_count == 50)
  {
      // End snippet from Lab 9 eecs_388_interrupts.cpp lines 32-36
      interrupt_count = 0;
      if (braking_state == max_break)
      {
        // Red flashing (interrupt driven, supplemented by lab 9)
        gpio_write(GREEN_12, OFF);
        gpio_write(BLUE_11, OFF);
        gpio_write(RED_13, led_state);
        if (led_state == OFF)
        {
          led_state = ON;
        }
        else
        {
          led_state = OFF;
        }
      }
      else if (braking_state == hard_break)
      {
        // Red static
        gpio_write(RED_13, ON);
        gpio_write(GREEN_12, OFF);
        gpio_write(BLUE_11, OFF);
      }
      else if (braking_state == slight_break)
      {
        // Red static + green static = yellow static
        gpio_write(RED_13, ON);
        gpio_write(GREEN_12, ON);
        gpio_write(BLUE_11, OFF);
      }
      else if (braking_state == no_break)
      {
        // Green static
        gpio_write(RED_13, OFF);
        gpio_write(GREEN_12, ON);
        gpio_write(BLUE_11, OFF);
      }
      // End snippet from Lab 9 eecs_388_interrupts.cpp lines 30, 49-65, 76

      // Task 5: Leverage the same 50ms timer to time our 500ms ON then OFF blinkers
      static uint8_t blinker_counter = 0;

      if (blinker_counter == 9)
      {
        if (which_blinker == LEFT_9)
        {
          previous_blinker = LEFT_9;
          gpio_write(LEFT_9, blinker_state);
          if (blinker_state == ON)
          {
            blinker_state = OFF;
          }
          else
          {
            blinker_state = ON;
          }
          gpio_write(RIGHT_10, OFF);
        }
        else if (which_blinker == RIGHT_10)
        {
          previous_blinker = RIGHT_10;
          gpio_write(RIGHT_10, blinker_state);
          if (blinker_state == ON)
          {
            blinker_state = OFF;
          }
          else
          {
            blinker_state = ON;
          }
          gpio_write(LEFT_9, OFF);
        }
        else
        {
          previous_blinker = 0;
          gpio_write(LEFT_9, OFF);
          gpio_write(RIGHT_10, OFF);
        }
      }

      blinker_counter = blinker_counter + 1;
      if (blinker_counter >= 10)
      {
        blinker_counter = 0;
      }
    }
  }

  // Inspired by the above snippet.
  // Runs when Timer1 reaches compare value and handles servo pulse timing
  ISR(TIMER1_COMPA_vect)
  {
    // Start a new pulse when the servo signal is LOW
    if (servo_status == 0)
    {
      // Capture matching durations before starting pulse
      uint16_t high_time = servo_high_time;
      servo_active_low_time = servo_low_time;

      gpio_write(GPIO_6, ON);

      servo_status = 1;

      // Timer1 ticks every 4 microsecs. Subtract 1 because counting starts at zero.
      set_cycles((high_time / 4) - 1);
    }
    else
    {
      // end the high pulse and hold low
      gpio_write(GPIO_6, OFF);

      servo_status = 0;

      set_cycles((servo_active_low_time / 4) - 1);
    }
  }

  // Receive one UART byte per interrupt
  ISR(USART_RX_vect) // From ATmega328P header
  {
    uint8_t errors = UCSR0A & 0b00011100; // read certain UCSR0A bits for any possible errors. ignore none error related bits
    uint8_t byte = UDR0;
    static uint8_t which_step = 0; // step 0 is the first header. 1= second header.2=distance low byte, 3=distance high byte. 4=checksum
    static uint8_t Dist_L = 0;
    static uint8_t Dist_H = 0;

    static uint8_t sum = 0;

    if (errors != 0)
    {
      which_step = 0; // go back to the start if an error flag is detected at any point of the interrupt
      return;         // Discard this interrupt and try again.
    }

    if (which_step == 0)
    {
      if (byte == 'Y') // We expect Y if it functions properly, and this will tell us where a packet starts
      {
        which_step = which_step + 1; // increment. if its not Y, we weren't on first header yet, and shouldn't continue
      }

      sum = byte; // Start a fresh checksum to be added on later
    }
    else if (which_step == 1)
    {
      if (byte == 'Z')
      {
        which_step = which_step + 1;
        sum = sum + byte; // We need to calculate the check sum as we go in interrupts
      }
      else if (byte != 'Y')
      {
        which_step = 0; // Reset to waiting for first state if the packet is somewhere else in the mix
      }
    }
    else if (which_step == 2)
    {
      Dist_L = byte;
      which_step = which_step + 1;
      
      sum = sum + byte;
    }
    else if (which_step == 3)
    {
      Dist_H = byte;
      which_step = which_step + 1;

      sum = sum + byte;
    }
    else if (which_step == 4)
    {
      if (sum == byte)
      {
        received_distance = Dist_L | ((uint16_t)Dist_H << 8); // store the high and low byte of distance reading as 1 variable
        distance_ready = 1; // indicate that we have a complete reading ready.
      }

      sum = sum + byte;
    }
    else if (which_step == 5)
    {
      sum = sum + byte;
    }
    else if (which_step == 6)
    {
      sum = sum + byte;
    }
    else if (which_step == 7)
    {
      sum = sum + byte;
    }
    else if (which_step == 8)
    {
      if (sum == byte)
      {
        received_distance = Dist_L | ((uint16_t)Dist_H << 8); // store the high and low byte of distance reading as 1 variable
        distance_ready = 1; // indicate that we have a complete reading ready.
      }

      which_step = 0;
    }
    else // shouldn't ever fire, but possible error handling
    {
      which_step = 0;
    }
  }