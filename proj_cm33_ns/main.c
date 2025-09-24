/*******************************************************************************
* File Name        : main.c
*
* Description      : This source file contains the main routine for non-secure
*                    application in the CM33 CPU
*
* Related Document : See README.md
*
********************************************************************************
* Copyright 2023-2025, Cypress Semiconductor Corporation (an Infineon company) or
* an affiliate of Cypress Semiconductor Corporation.  All rights reserved.
*
* This software, including source code, documentation and related
* materials ("Software") is owned by Cypress Semiconductor Corporation
* or one of its affiliates ("Cypress") and is protected by and subject to
* worldwide patent protection (United States and foreign),
* United States copyright laws and international treaty provisions.
* Therefore, you may use this Software only as provided in the license
* agreement accompanying the software package from which you
* obtained this Software ("EULA").
* If no EULA applies, Cypress hereby grants you a personal, non-exclusive,
* non-transferable license to copy, modify, and compile the Software
* source code solely for use in connection with Cypress's
* integrated circuit products.  Any reproduction, modification, translation,
* compilation, or representation of this Software except as specified
* above is prohibited without the express written permission of Cypress.
*
* Disclaimer: THIS SOFTWARE IS PROVIDED AS-IS, WITH NO WARRANTY OF ANY KIND,
* EXPRESS OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, NONINFRINGEMENT, IMPLIED
* WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE. Cypress
* reserves the right to make changes to the Software without notice. Cypress
* does not assume any liability arising out of the application or use of the
* Software or any product or circuit described in the Software. Cypress does
* not authorize its products for use in any products where a malfunction or
* failure of the Cypress product may reasonably be expected to result in
* significant property damage, injury or death ("High Risk Product"). By
* including Cypress's product in a High Risk Product, the manufacturer
* of such system or application assumes all risk of such use and in doing
* so agrees to indemnify Cypress against all liability.
*******************************************************************************/

/*******************************************************************************
* Header Files
*******************************************************************************/
#include "retarget_io_init.h"


/*******************************************************************************
* Macros
*******************************************************************************/
#define DELAY_SHORT_MS           (250U)   /* milliseconds */
#define DELAY_LONG_MS            (500U)   /* milliseconds */
#define LED_BLINK_COUNT          (4U)
#define GPIO_INTERRUPT_PRIORITY  (7U)
#define DEBOUNCE_DELAY_MS        (300U)
#define INIT_COUNT               (0U)

/* The timeout value in microseconds used to wait for the CM55 core to be
 * booted.
 */
#define CM55_BOOT_WAIT_TIME_USEC (10U)

/*******************************************************************************
* Global Variables
*******************************************************************************/
/* Flag to be set on button press event*/
volatile bool gpio_intr_flag = true;

/* Interrupt config structure */
cy_stc_sysint_t intrCfg =
{
    CYBSP_USER_BTN_IRQ,       /* Interrupt source */
    GPIO_INTERRUPT_PRIORITY   /* Interrupt priority */
};

/*******************************************************************************
* Function Definitions
*******************************************************************************/

/*******************************************************************************
* Function Name: gpio_interrupt_handler
********************************************************************************
* Summary:
* GPIO interrupt handler.
*******************************************************************************/
static void gpio_interrupt_handler(void)
{
    /* USER_BTN debounce delay */
    Cy_SysLib_Delay(DEBOUNCE_DELAY_MS);

    /* Check if the interrupt was from the user button's port and pin */
    if (Cy_GPIO_GetInterruptStatus(CYBSP_USER_BTN1_PORT, CYBSP_USER_BTN1_PIN))
    {
        /* Set the interrupt flag */
        gpio_intr_flag = true;

        /* Clear the interrupt for User Button 1*/
        Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN_PORT, CYBSP_USER_BTN_PIN);
        NVIC_ClearPendingIRQ(CYBSP_USER_BTN_IRQ);
    }

    /* CYBSP_USER_BTN1 (SW2) and CYBSP_USER_BTN2 (SW4) share the same port in
    * the PSOC™ Edge E84 evaluation kit and hence they share the same NVIC IRQ
    * line. Since both the buttons are configured for falling edge interrupt in
    * the BSP, pressing any button will trigger the execution of this ISR. Therefore,
    * we must clear the interrupt flag of the user button (CYBSP_USER_BTN2) to avoid
    * issues in case if user presses BTN2 by mistake.
    */
    #if defined(CYBSP_USER_BTN2_ENABLED)
        Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN2_PORT, CYBSP_USER_BTN2_PIN);
        NVIC_ClearPendingIRQ(CYBSP_USER_BTN2_IRQ);
    #endif
}

/*******************************************************************************
* Function Name: main
********************************************************************************
* Summary:
*  System entrance point. This function configures and initializes the GPIO
*  interrupt, updates the delay on every GPIO interrupt, blinks the LED and
*  enters system deepsleep mode.
*
* Parameters:
*  void
*
* Return:
*  int
*
*******************************************************************************/
int main(void)
{
    cy_rslt_t result;
    bool initial_iteration = true;
    uint32_t count = INIT_COUNT;
    uint32_t delay_led_blink = DELAY_SHORT_MS;

    /* Initialize the device and board peripherals */
    result = cybsp_init();

    /* Board initialization failed. Stop program execution */
    if (CY_RSLT_SUCCESS != result)
    {
        handle_app_error();
    }

    /* Initialize retarget-io middleware */
    init_retarget_io();

    /* \x1b[2J\x1b[;H - ANSI ESC sequence for clear screen */
    printf("\x1b[2J\x1b[;H");

    printf("************************ "
           "PSOC Edge MCU: GPIO Interrupt "
           "************************ \r\n\n");

    /* Enable global interrupts */
    __enable_irq();

    /* CYBSP_USER_BTN1 (SW2) and CYBSP_USER_BTN2 (SW4) share the same port in the
    * PSOC™ Edge E84 evaluation kit and hence they share the same NVIC IRQ line.
    * Since both are configured in the BSP via the Device Configurator, the
    * interrupt flags for both the buttons are set right after they get initialized
    * through the call to cybsp_init(). The flags must be cleared before initializing
    * the interrupt, otherwise the interrupt line will be constantly asserted.
    */
    Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN1_PORT, CYBSP_USER_BTN1_PIN);
    NVIC_ClearPendingIRQ(CYBSP_USER_BTN1_IRQ);
    #if defined(CYBSP_USER_BTN2_ENABLED)
        Cy_GPIO_ClearInterrupt(CYBSP_USER_BTN2_PORT, CYBSP_USER_BTN2_PIN);
        NVIC_ClearPendingIRQ(CYBSP_USER_BTN2_IRQ);
    #endif

    /* Initialize the interrupt and register interrupt callback */
    cy_en_sysint_status_t btn_interrupt_init_status = Cy_SysInt_Init(&intrCfg,
            &gpio_interrupt_handler);
    if(CY_SYSINT_SUCCESS == btn_interrupt_init_status)
    {
        printf("Successfully initialized GPIO Interrupt\n");
    }
    else
    {
        printf("Failed to initialize GPIO Interrupt\n");
        handle_app_error();
    }

    /* Enable the interrupt in the NVIC */
    NVIC_EnableIRQ(intrCfg.intrSrc);

    /* Set idle power mode configuration of System SRAM (SOCMEM) to deepsleep */
    Cy_SysPm_SetSOCMEMDeepSleepMode(CY_SYSPM_MODE_DEEPSLEEP);

    /* Enable CM55. */
    Cy_SysEnableCM55(MXCM55,CY_CM55_APP_BOOT_ADDR, CM55_BOOT_WAIT_TIME_USEC);

    for (;;)
    {
        /* Check the interrupt status */
        if (true == gpio_intr_flag)
        {
            gpio_intr_flag = false;

            if(!initial_iteration)
            {
                printf("User Button 1 press detected!\n");
            }
            else
            {
                initial_iteration = false;
            }

            printf("Entering System deepsleep..\n\n");

            /* Update LED toggle delay */
            if (DELAY_LONG_MS == delay_led_blink)
            {
                delay_led_blink = DELAY_SHORT_MS;
            }
            else
            {
                delay_led_blink = DELAY_LONG_MS;
            }

            /* Blink USER LED1 four times */
            for (count = INIT_COUNT; count < LED_BLINK_COUNT; count++)
            {

                Cy_GPIO_Write(CYBSP_USER_LED_PORT, CYBSP_USER_LED_NUM,
                        CYBSP_LED_STATE_ON);
                Cy_SysLib_Delay(delay_led_blink);
                Cy_GPIO_Write(CYBSP_USER_LED_PORT, CYBSP_USER_LED_NUM,
                        CYBSP_LED_STATE_OFF);
                Cy_SysLib_Delay(delay_led_blink);

            }

            /* Enter deep sleep mode */
            Cy_SysPm_CpuEnterDeepSleep(CY_SYSPM_WAIT_FOR_INTERRUPT);
        }
    }
}


/* [] END OF FILE */
