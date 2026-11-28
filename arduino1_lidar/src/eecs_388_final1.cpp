/******************************************************************************
 *   Header Includes
 *******************************************************************************/
#include <Arduino.h>
#include <stdint.h>
#include <stdio.h>

#include "eecs_388_lib.h"

// task 3 setup
uint16_t dist = 0; /*globally declared - LIDAR distance data is 16 bits. */

unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 200; // sends data every 200ms

bool validFrame = false;
/******************************************************************************
 *   Function: setup() - Initializes the Arduino System
 *      Pre condition:
 *          Hardware must be properly connected (sensors, LEDS, etc.)
 *      Post condition:
 *          Runs initialization calls one time on power up
 *          Input/Output (IO) pins are configured
 *******************************************************************************/
// task 3 sending distance to arduino2
void sendDistance(uint16_t distance)
{
    uint8_t low = distance & 0xFF;         // lower byte
    uint8_t high = (distance >> 8) & 0xFF; // higher byte

    ser_write('Y');       // first packet header
    ser_write('Z');       // second packet header
    ser_write(low);        // send lower byte
    ser_write(high);       // send higher byte
    ser_write('Y' + 'Z' + low + high); // send checksum
}

void setup()
{
    uart_init();

    return;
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
    ser_printline("Setup completed.");
    ser_write('\n');

    while (1)
    {
        /*
            - read a data frame from the TFmini sensor

            - from Table 6, we know each LIDAR measurement sends 9 bytes
            - the function `ser_read()` can process 1 byte per function call

            - This if-statement below will read (and check) the first two bytes of a valid data frame
            - You will need to write code to read the subsequent bytes to get the distance data
            - You will need to process the data received from the sensor to get the correct distance value
        */

        /*

                - print the measured value to the console (i.e. the serial monitor)
                - You can use ser_printf() or ser_printline() or ser_write()

                - Helpful guide for printing with variadic function similiar to printf()
                - https://en.cppreference.com/w/cpp/io/c/fprintf


                - Send the distance to Arduino2
        */

        // Snippet from Lab 4 tfmini.cpp lines 61-81
        uint8_t one = ser_read();
        if ('Y' == one)
        {
            uint8_t two = ser_read();
            if ('Y' == two)
            {
                uint8_t Dist_L = ser_read(); // third byte
                uint8_t Dist_H = ser_read(); // fourth byte

                uint8_t five = ser_read();
                uint8_t six = ser_read();
                uint8_t seven = ser_read();
                uint8_t eight = ser_read();
                uint8_t NINE = ser_read();

                uint8_t sum = one + two + Dist_L + Dist_H + five + six + seven + eight;

                if (NINE == sum)
                {

                    dist = Dist_L | ((uint16_t)Dist_H << 8);
                    validFrame = true;
                }
            }
        }
        // End snippet from Lab 4 tfmini.cpp lines 61-81

        // task 3 sending distance every 200 ms
        unsigned long currentTime = millis(); // get number of milliseconds since the arudino board 1 started

        if (validFrame && (currentTime - lastSendTime >= SEND_INTERVAL)) // checks if the frame is valid and if 200 ms has passed since the last send
        {
            lastSendTime = currentTime;
            sendDistance(dist); // sends the latest distance value to arduino2
        }
    }

    return;
}

// Snippet from this project eecs_388_final2.cpp ISR(USART_RX_vect)
// ADAPTED: Instead of using UART ISR to recieve transmissions from Arduino 1 to 2,
// make Arduino 1 recieve interrupt transmissions from the LIDAR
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
      if (byte == 'Y')
      {
        which_step = which_step + 1;
        sum = sum + byte; // We need to calculate the check sum as we go in interrupts
      }
      else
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
      which_step = which_step + 1;
    }
    else if (which_step == 5)
    {
      sum = sum + byte;
      which_step = which_step + 1;
    }
    else if (which_step == 6)
    {
      sum = sum + byte;
      which_step = which_step + 1;
    }
    else if (which_step == 7)
    {
      sum = sum + byte;
      which_step = which_step + 1;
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
// End snippet from this project eecs_388_final2.cpp ISR(USART_RX_vect)