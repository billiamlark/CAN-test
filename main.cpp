#include <Arduino.h>
#include "esp_twai.h"
#include "esp_twai_onchip.h"


uint8_t x;
const int yellowButt = 19;
const int greenButt = 23;
const int rxID = 0x12; 
volatile uint8_t yellowData = 0;
volatile uint8_t greenData = 0;
volatile uint8_t rxdata = 0;
volatile bool rxflag = false;

twai_node_handle_t twai_handle = NULL;
hw_timer_t *  heartbeat_timer = NULL;
volatile uint8_t send_data[2] = {0,1};
twai_frame_t tx_msg = {
    .header ={
      .id = 0x10, // CAN message ID lower values are higher priority on the bus, so 0x10 is a relatively high priority message
      .ide = false, // This just means don't use extended frame format 
    },
    .buffer = (uint8_t*)&greenData, // Point to the data we want to send
    .buffer_len = sizeof(greenData), // This just specifies the lengt h of the data we're sending, which is 1 byte in this case
};

void IRAM_ATTR button_callback(void* arg){
  int pin = *((int*)arg);
  if (pin == yellowButt){
    tx_msg.header.id = 0x11; // CAN message ID lower values are higher priority on the bus, so 0x10 is a relatively high priority message
    yellowData++;
    yellowData %= 4;
    digitalWrite(22, HIGH); 
   memcpy(tx_msg.buffer, (uint8_t*)&yellowData, sizeof(yellowData)); // Update the data field of the CAN message with the current value of x
  } else if (pin == greenButt){
    tx_msg.header.id = 0x12; // CAN message ID lower values are higher priority on the bus, so 0x10 is a relatively high priority message
    greenData++;
    greenData %= 4;
    digitalWrite(22, LOW); 
   memcpy(tx_msg.buffer, (uint8_t*)&greenData, sizeof(greenData)); // Update the data field of the CAN message with the current value of x

  }
ESP_ERROR_CHECK(twai_node_transmit(twai_handle, &tx_msg,0));
}
static bool IRAM_ATTR twai_rx_cb(twai_node_handle_t handle, const twai_rx_done_event_data_t* event_data, void* user_ctx){
  uint8_t rx_data[1];
  twai_frame_t rx_msg = {
    .buffer = rx_data,
    .buffer_len = sizeof(rx_data),
  };
  // // Serial.println("Received CAN message");
  if(ESP_OK == twai_node_receive_from_isr(handle, &rx_msg)){
    if(rx_data[0]%2 == 1){
      digitalWrite(22, HIGH);
    } else {
      digitalWrite(22, LOW);
    }
    if(rx_data[0]>>1%2 == 1){
      digitalWrite(19, HIGH);
    } else {
      digitalWrite(19, LOW);
    }
  }

  return true;

}
void setup() {
  //Serial setup for debugging
  Serial.begin(115200);
  pinMode(22, OUTPUT);
  digitalWrite(22, LOW);
  pinMode(yellowButt, INPUT_PULLDOWN);
  attachInterruptArg(digitalPinToInterrupt(yellowButt), button_callback, (void*) &yellowButt, RISING);
  pinMode(greenButt, INPUT_PULLDOWN);
  attachInterruptArg(digitalPinToInterrupt(greenButt), button_callback, (void*) &greenButt, RISING);
  // CAN bus configuration
  twai_onchip_node_config_t twai_config = {
    .io_cfg ={
      .tx = GPIO_NUM_2, //Pin assignments for CAN TX and RX
      .rx = GPIO_NUM_15,
    },
    .bit_timing = {
      .bitrate = 500000, // Set CAN bus bitrate to 500 kbps
    }, 
    .tx_queue_depth = 5, // This isn't strictly necessary for basic operation, but it allows for buffering multiple messages if needed
  };
  twai_event_callbacks_t twai_callbacks = {
    .on_rx_done = twai_rx_cb, // Call the twai_rx_cb function whenever a CAN message is received
  };
//Start CAN Node
  ESP_ERROR_CHECK(twai_new_node_onchip( &twai_config,&twai_handle));
  ESP_ERROR_CHECK(twai_node_register_event_callbacks(twai_handle, &twai_callbacks,NULL));
  twai_mask_filter_config_t mfilter_cfg ={
    .id = rxID,
    .mask = 0xFFFFFFFF, // This mask means that all bits of the ID must match for the filter to pass
    .is_ext = false,
  };
  ESP_ERROR_CHECK(twai_node_config_mask_filter(twai_handle, 0 , &mfilter_cfg));
  ESP_ERROR_CHECK(twai_node_enable(twai_handle));
  heartbeat_timer = timerBegin(1000000); // Create a hardware timer with a prescaler of 80 (1 tick = 1 microsecond)
  timerAlarm(heartbeat_timer, 1000000, true, 0); // Set the timer to trigger every 1 millisecond (1,000 microseconds) and auto-reload
  timerStart(heartbeat_timer);
  // timerStop(heartbeat_timer);
  x=1;
}

void loop() {
  // Serial.printf("Looping\n");
  if(rxflag){
    Serial.printf("Received CAN message with data: %d\n", rxdata);
    rxflag = false;
    digitalWrite(22, HIGH); 
  }
  //This is a message once a second with an incrementing value in the data field.
  // send_data[0] = x;
  // send_data[1] = 1;
  // x++;
  // Serial.printf("Sent: %d\n", send_data[0]);
  // if(x > 80) x = 0;
  // char text[16];
  // sprintf(text, "Sent: %d", send_data[0]);
  // // controlPanel.setDisplayText("CAN_HB", text);
  // memcpy(tx_msg.buffer, (uint8_t*)send_data, sizeof(send_data)); // Update the data field of the CAN message with the current value of x
  // ESP_ERROR_CHECK(twai_node_transmit(twai_handle, &tx_msg,0));
  // delay(100); 
}
