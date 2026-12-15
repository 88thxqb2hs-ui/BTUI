/*
  BTUI_BLETransport — BLE transport for the BTUI library on ESP32.
  Uses Nordic UART Service (NUS) — the same one the Android app uses.

  Include order: #include <BTUI.h> first, then #include <BTUI_BLETransport.h>
  (include it AFTER BTUI.h; it works on ESP32 only, the BLE library
  already ships with the ESP32 core for Arduino).

  Usage:
    BTUI_BLETransport ble;
    BTUI ui;
    void setup(){ ble.begin("MyRobot"); ui.begin(ble); ... }
    void loop(){ ui.loop(); ... }
*/
#pragma once
#if defined(ESP32)

#include <Arduino.h>
#include <Stream.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#ifndef BTUI_BLE_NAME
#define BTUI_BLE_NAME "BTUI-ESP32"
#endif

#define BTUI_BLE_SVC  "6e400001-b5a3-f393-e0a9-e50e24dcca9e"
#define BTUI_BLE_RX   "6e400002-b5a3-f393-e0a9-e50e24dcca9e" // the app writes here
#define BTUI_BLE_TX   "6e400003-b5a3-f393-e0a9-e50e24dcca9e" // ESP32 notifies here

#ifndef BTUI_BLE_CHUNK
#define BTUI_BLE_CHUNK 20   // safe with any MTU
#endif

class BTUI_BLETransport : public Stream,
                          private BLECharacteristicCallbacks,
                          private BLEServerCallbacks {
public:
  void begin(const char* name = BTUI_BLE_NAME) {
    BLEDevice::init(name);
    _server = BLEDevice::createServer();
    _server->setCallbacks(this);
    BLEService* svc = _server->createService(BTUI_BLE_SVC);

    _rxChar = svc->createCharacteristic(BTUI_BLE_RX, BLECharacteristic::PROPERTY_WRITE);
    _rxChar->setCallbacks(this);

    _txChar = svc->createCharacteristic(BTUI_BLE_TX, BLECharacteristic::PROPERTY_NOTIFY);
    _txChar->addDescriptor(new BLE2902());

    svc->start();
    BLEAdvertising* adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(BTUI_BLE_SVC);
    adv->setScanResponse(true);
    BLEDevice::startAdvertising();
  }

  bool connected() { return _connected; }

  // ---------- Stream ----------
  int available() override {
    return (_rHead - _rTail + sizeof(_rbuf)) % sizeof(_rbuf);
  }

  int read() override {
    if (_rHead == _rTail) return -1;
    uint8_t c = _rbuf[_rTail];
    _rTail = (_rTail + 1) % sizeof(_rbuf);
    return c;
  }

  int peek() override {
    if (_rHead == _rTail) return -1;
    return _rbuf[_rTail];
  }

  size_t write(uint8_t c) override {
    if (!_connected) return 1;
    _tbuf[_tlen++] = (char)c;
    if (c == '\n' || _tlen >= BTUI_BLE_CHUNK) flushOut();
    return 1;
  }

  size_t write(const uint8_t* buffer, size_t size) override {
    size_t n = 0;
    while (n < size) n += write(buffer[n]);
    return n;
  }

  void flush() override { if (_tlen) flushOut(); }

private:
  void flushOut() {
    if (!_connected || _tlen == 0) { _tlen = 0; return; }
    _txChar->setValue((uint8_t*)_tbuf, _tlen);
    _txChar->notify();
    _tlen = 0;
  }

  void pushByte(uint8_t c) {
    uint16_t next = (_rHead + 1) % sizeof(_rbuf);
    if (next != _rTail) { _rbuf[_rHead] = c; _rHead = next; }
  }

  void onWrite(BLECharacteristic* ch) override {
    std::string v = ch->getValue();
    for (size_t i = 0; i < v.length(); i++) pushByte((uint8_t)v[i]);
  }

  void onConnect(BLEServer*) override { _connected = true; }
  void onDisconnect(BLEServer*) override {
    _connected = false;
    _tlen = 0;
    BLEDevice::startAdvertising(); // advertising again so the app can reconnect
  }

  BLEServer*         _server = nullptr;
  BLECharacteristic* _rxChar = nullptr;
  BLECharacteristic* _txChar = nullptr;
  volatile bool      _connected = false;
  uint8_t            _rbuf[256];
  volatile uint16_t  _rHead = 0, _rTail = 0;
  char               _tbuf[BTUI_BLE_CHUNK];
  uint8_t            _tlen = 0;
};

#endif // ESP32
