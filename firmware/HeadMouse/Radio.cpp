// SPDX-FileCopyrightText: 2026 Michał Maciak (pirAACi)
// SPDX-License-Identifier: MPL-2.0
#include <bluefruit.h>
#include <InternalFileSystem.h>
#include <rtos.h>
#include "App.h"
#include "Radio.h"
#include "Storage.h"

namespace {
class MouseService : public BLEHidGeneric {
 public:
  MouseService() : BLEHidGeneric(2) {}
  BLECharacteristic& input() { return _chr_inputs[0]; }
  BLECharacteristic& stick() { return _chr_inputs[1]; }
};

MouseService hid;
BLEDis dis;
BLEBas battery;
// Bluefruit's 128-bit UUID arrays use least-significant byte first.
const uint8_t overlayServiceUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x10,0x00,0x8d,0x6f};
const uint8_t overlayControlUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x11,0x00,0x8d,0x6f};
const uint8_t overlayStatusUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x12,0x00,0x8d,0x6f};
const uint8_t configCommandUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x13,0x00,0x8d,0x6f};
const uint8_t configReplyUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x14,0x00,0x8d,0x6f};
BLECharacteristic configCommand(configCommandUuid), configReply(configReplyUuid);
const uint8_t bindingControlUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x15,0x00,0x8d,0x6f};
const uint8_t bindingStatusUuid[] = {0x8b,0x74,0x91,0x2e,0x66,0x83,0x43,0x97,0xa1,0x4c,0x7b,0x24,0x16,0x00,0x8d,0x6f};
BLECharacteristic bindingControl(bindingControlUuid), bindingStatus(bindingStatusUuid);
uint8_t bindingPacket[16];
bool bindingPending = false;
uint32_t bindingGeneration = 0;
uint8_t configPacket[20];
bool configPending = false;
uint32_t configGeneration = 0;
BLEService overlayService(overlayServiceUuid);
BLECharacteristic overlayControl(overlayControlUuid), overlayStatus(overlayStatusUuid);
uint8_t overlayPacket[12] = {};
bool overlayPending = false;
uint32_t overlayGeneration = 0;
// Older Windows service tables sometimes expose only the live overlay pair.
// Route tagged requests through the same checks/queues as the dedicated pairs.
bool configViaOverlay = false, bindingViaOverlay = false;
bool replyConfigViaOverlay = false, replyBindingViaOverlay = false;
bool sharedReply = false;
uint32_t sharedAt = 0;
const uint8_t descriptor[] = {
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,  // Generic Desktop, Mouse, Application
  0x85, 0x01, 0x09, 0x01, 0xA1, 0x00,  // Report ID 1, Pointer, Physical
  0x05, 0x09, 0x19, 0x01, 0x29, 0x02,  // Buttons 1..2
  0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x02, 0x81, 0x02,
  0x75, 0x06, 0x95, 0x01, 0x81, 0x03,  // six padding bits
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, // X, Y, Wheel
  0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
  0xC0, 0xC0,
  0x05, 0x01, 0x09, 0x05, 0xA1, 0x01, 0x85, 0x02,  // Game Pad, report ID 2
  0x09, 0x30, 0x09, 0x31, 0x15, 0x81, 0x25, 0x7F,  // absolute signed X and Y
  0x75, 0x08, 0x95, 0x02, 0x81, 0x02, 0xC0
};
uint16_t reportLengths[] = {sizeof(MouseReport), 2};
const char* ownerPath = "/head.host";
struct Owner {
  uint32_t version;
  ble_gap_id_key_t id;
};
Owner owner{};
bool hasOwner = false;
bool ownerUnreadable = false;
bool ignoringLinks = false;
bool started = false;
bool serviceChangedSent = false;
uint8_t changeAttempts = 0;
uint32_t lastChangeAttempt = 0;
uint32_t acceptedGeneration = 0, lastSaveAttempt = 0;
struct Peer {
  uint32_t generation = 0;
  uint16_t handle = BLE_CONN_HANDLE_INVALID;
  bool encryptedBond = false;
  bool rejected = false;
  ble_gap_addr_t identity{};
} peer;

void configWritten(uint16_t, BLECharacteristic*, uint8_t*, uint16_t);
void bindingWritten(uint16_t, BLECharacteristic*, uint8_t*, uint16_t);

void overlayWritten(uint16_t connection, BLECharacteristic* source, uint8_t* data, uint16_t length) {
  if (length == sizeof(configPacket) && data[0] == 'c') {
    configWritten(connection, source, data, length);
    return;
  }
  if (length == sizeof(bindingPacket) && data[0] == 'm') {
    bindingWritten(connection, source, data, length);
    return;
  }
  if (length != 12 || data[0] != 'H' || data[1] != 1 || data[2] < 1 || data[2] > 3) return;
  taskENTER_CRITICAL();
  if (connection == peer.handle && peer.encryptedBond && !peer.rejected && !overlayPending) {
    memcpy(overlayPacket, data, 12);
    overlayGeneration = peer.generation;
    overlayPending = true;
  }
  taskEXIT_CRITICAL();
}

void configWritten(uint16_t connection, BLECharacteristic* source, uint8_t* data, uint16_t length) {
  bool shared = source == &overlayControl;
  if (length != sizeof(configPacket) || data[0] != (shared ? 'c' : 'C')) return;
  taskENTER_CRITICAL();
  if (connection == peer.handle && peer.encryptedBond && !peer.rejected && !configPending) {
    memcpy(configPacket, data, sizeof(configPacket));
    configPacket[0] = 'C';
    configViaOverlay = shared;
    configGeneration = peer.generation;
    configPending = true;
  }
  taskEXIT_CRITICAL();
}

void bindingWritten(uint16_t connection, BLECharacteristic* source, uint8_t* data, uint16_t length) {
  bool shared = source == &overlayControl;
  if (length != sizeof(bindingPacket) || data[0] != (shared ? 'm' : 'M') || data[1] != 1) return;
  taskENTER_CRITICAL();
  if (connection == peer.handle && peer.encryptedBond && !peer.rejected && !bindingPending) {
    memcpy(bindingPacket, data, length);
    bindingPacket[0] = 'M';
    bindingViaOverlay = shared;
    bindingGeneration = peer.generation;
    bindingPending = true;
  }
  taskEXIT_CRITICAL();
}

bool sameAddress(const ble_gap_addr_t& a, const ble_gap_addr_t& b) {
  return a.addr_type == b.addr_type && memcmp(a.addr, b.addr, sizeof(a.addr)) == 0;
}

void handleEvent(ble_evt_t* event) {
  // Runs in Bluefruit's event task after security and GATT have handled the event.
  uint16_t type = event->header.evt_id;
  uint16_t handle = event->evt.common_evt.conn_handle;
  if (type == BLE_GAP_EVT_DISCONNECTED) {
    overlayPending = false;
    ++peer.generation;
    peer.handle = BLE_CONN_HANDLE_INVALID;
    peer.encryptedBond = false;
    return;
  }
  if (type == BLE_GAP_EVT_CONNECTED) {
    serviceChangedSent = false;
    changeAttempts = 0;
    ++peer.generation;
    peer.handle = handle;
    peer.encryptedBond = false;
    peer.rejected = false;
    const auto& address = event->evt.gap_evt.params.connected.peer_addr;
    bool foreign = hasOwner && !sameAddress(address, owner.id.id_addr_info)
                && !Bluefruit.Security.resolveAddress(&address, &owner.id.id_info);
    if (ignoringLinks || ownerUnreadable || foreign) {
      peer.rejected = true;
      sd_ble_gap_disconnect(handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
      return;
    }
    Bluefruit.Connection(handle)->requestPairing();
    return;
  }
  // A remembered host must prove possession of its saved link key. Fresh
  // pairing (including repair after losing keys) requires USB "forget".
  if (type == BLE_GAP_EVT_SEC_PARAMS_REQUEST && hasOwner) {
    peer.rejected = true;
    peer.encryptedBond = false;
    sd_ble_gap_disconnect(handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
    return;
  }
  if (type == BLE_GATTS_EVT_WRITE && handle == peer.handle) {
    const auto& write = event->evt.gatts_evt.params.write;
    if (write.handle == hid.input().handles().cccd_handle && write.len >= 1 && !(write.data[0] & 1))
      ++peer.generation;  // never replay an edge after a subscription was turned off
  }
  if (type == BLE_GAP_EVT_CONN_SEC_UPDATE || type == BLE_GAP_EVT_AUTH_STATUS) {
    BLEConnection* connection = Bluefruit.Connection(handle);
    if (!connection || handle != peer.handle) return;
    peer.encryptedBond = !peer.rejected && connection->secured() && connection->bonded();
    if (peer.encryptedBond) peer.identity = connection->getPeerAddr();
  }
}
}

bool startRadio(bool enableBattery, uint8_t batteryPercent) {
  Bluefruit.autoConnLed(false);
  if (!Bluefruit.begin(1, 0) || !InternalFS.exists(BOND_DIR_PRPH)) return false;
  hasOwner = readRecord(ownerPath, &owner, sizeof(owner)) && owner.version == 1;
  ownerUnreadable = !hasOwner && InternalFS.exists(ownerPath);
  Bluefruit.setName("HeadMouse");
  Bluefruit.setTxPower(0);
  Bluefruit.Security.setIOCaps(false, false, false);
  Bluefruit.Periph.setConnInterval(10, 16);
  dis.setModel("XIAO nRF52840 Sense");
  dis.setFirmwareRev(HeadMouseVersion);
  hid.setReportMap(descriptor, sizeof(descriptor));
  hid.setReportLen(reportLengths);
  hid.setHidInfo(0x0111, 0, 0x02);  // normally connectable
  if (dis.begin() || hid.begin()) return false;
  // Keep HID handles stable and place overlay before the optional battery
  // service, so overlay handles do not change between USB and battery boots.
  if (overlayService.begin()) return false;
  overlayControl.setProperties(CHR_PROPS_WRITE);
  overlayControl.setPermission(SECMODE_NO_ACCESS, SECMODE_ENC_NO_MITM);
  overlayControl.setMaxLen(20);
  overlayControl.setWriteCallback(overlayWritten, false);
  if (overlayControl.begin()) return false;
  overlayStatus.setProperties(CHR_PROPS_READ);
  overlayStatus.setPermission(SECMODE_ENC_NO_MITM, SECMODE_NO_ACCESS);
  overlayStatus.setMaxLen(138);
  if (overlayStatus.begin()) return false;
  configCommand.setProperties(CHR_PROPS_WRITE);
  configCommand.setPermission(SECMODE_NO_ACCESS, SECMODE_ENC_NO_MITM);
  configCommand.setFixedLen(20);
  configCommand.setWriteCallback(configWritten, false);
  if (configCommand.begin()) return false;
  configReply.setProperties(CHR_PROPS_READ);
  configReply.setPermission(SECMODE_ENC_NO_MITM, SECMODE_NO_ACCESS);
  configReply.setMaxLen(136);
  if (configReply.begin()) return false;
  const uint8_t emptyReply[8] = {};
  configReply.write(emptyReply, sizeof(emptyReply));
  bindingControl.setProperties(CHR_PROPS_WRITE);
  bindingControl.setPermission(SECMODE_NO_ACCESS, SECMODE_ENC_NO_MITM);
  bindingControl.setFixedLen(16);
  bindingControl.setWriteCallback(bindingWritten, false);
  if (bindingControl.begin()) return false;
  bindingStatus.setProperties(CHR_PROPS_READ);
  bindingStatus.setPermission(SECMODE_ENC_NO_MITM, SECMODE_NO_ACCESS);
  bindingStatus.setFixedLen(20);
  if (bindingStatus.begin()) return false;
  if (enableBattery && (battery.begin() || !battery.write(batteryPercent))) return false;
  Bluefruit.setAppearance(BLE_APPEARANCE_HID_MOUSE);
  auto& advertising = Bluefruit.Advertising;
  if (!advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE)
      || !advertising.addAppearance(BLE_APPEARANCE_HID_MOUSE) || !advertising.addService(hid)
      || !Bluefruit.ScanResponse.addService(overlayService) || !Bluefruit.ScanResponse.addName()) return false;
  Bluefruit.setEventCallback(handleEvent);
  advertising.restartOnDisconnect(true);
  advertising.setInterval(48, 800);
  advertising.setFastTimeout(20);
  started = advertising.start(0);
  return started;
}

Link currentLink() {
  // Snapshot before any flash access. A reconnect may reuse the same handle.
  taskENTER_CRITICAL();
  Peer snapshot = peer;
  taskEXIT_CRITICAL();
  Link link{snapshot.generation, snapshot.handle, snapshot.handle != BLE_CONN_HANDLE_INVALID, false};
  if (ignoringLinks && !link.connected) {
    Bluefruit.Periph.clearBonds();
    if (!InternalFS.exists(ownerPath) || InternalFS.remove(ownerPath)) NVIC_SystemReset();
    ignoringLinks = false;
    ownerUnreadable = true;
    Serial.println("ERR clearing host; retry forget");
  }
  if (!started || !link.connected || !snapshot.encryptedBond || ignoringLinks || ownerUnreadable) return link;
  if (acceptedGeneration != link.generation) {
    if (hasOwner && !sameAddress(snapshot.identity, owner.id.id_addr_info)) return link;
    if (!hasOwner) {
      if (millis() - lastSaveAttempt < 200) return link;
      lastSaveAttempt = millis();
      bond_keys_t keys{};
      if (!bond_load_keys(BLE_GAP_ROLE_PERIPH, &snapshot.identity, &keys)) return link;
      Owner candidate{1, keys.peer_id};
      if (!writeRecord(ownerPath, &candidate, sizeof(candidate))) return link;
      taskENTER_CRITICAL();
      owner = candidate;
      hasOwner = true;
      taskEXIT_CRITICAL();
    }
    acceptedGeneration = link.generation;
    sharedReply = false;
  }
  // The host may not have restored its subscription yet during encryption.
  // Only a queued indication counts. Bound retries to the first few seconds.
  const uint32_t now = millis();
  if (!serviceChangedSent && changeAttempts < 8 &&
      (!changeAttempts || now - lastChangeAttempt >= 500)) {
    vTaskSuspendAll();
    if (peer.generation == link.generation && peer.encryptedBond) {
      lastChangeAttempt = now;
      ++changeAttempts;
      serviceChangedSent = sd_ble_gatts_service_changed(link.handle, 1, 0xffff) == NRF_SUCCESS;
    }
    xTaskResumeAll();
  }
  vTaskSuspendAll();
  link.ready = peer.generation == link.generation && hid.input().notifyEnabled(link.handle);
  xTaskResumeAll();
  return link;
}

static bool sendHid(const Link& link, BLECharacteristic& characteristic, const void* report, uint16_t length) {
  // Nonblocking HVX. Preserve button edges on NRF_ERROR_RESOURCES. The BLE
  // event task cannot recycle the handle between the generation check and HVX.
  ble_gatts_hvx_params_t params{};
  params.handle = characteristic.handles().value_handle;
  params.type = BLE_GATT_HVX_NOTIFICATION;
  params.p_len = &length;
  params.p_data = static_cast<const uint8_t*>(report);
  vTaskSuspendAll();
  bool sent = link.ready && peer.generation == link.generation && peer.encryptedBond
           && sd_ble_gatts_hvx(link.handle, &params) == NRF_SUCCESS;
  xTaskResumeAll();
  return sent;
}

bool sendMouse(const Link& link, const MouseReport& report) {
  return sendHid(link, hid.input(), &report, sizeof(report));
}

bool sendStick(const Link& link, int8_t x, int8_t y) {
  const int8_t report[] = {x, y};
  return sendHid(link, hid.stick(), report, sizeof(report));
}

bool takeBindingCommand(uint8_t packet[16], const Link& link) {
  taskENTER_CRITICAL();
  bool available = bindingPending && link.ready && bindingGeneration == link.generation;
  if (available) memcpy(packet, bindingPacket, 16);
  replyBindingViaOverlay = available && bindingViaOverlay;
  bindingPending = false;
  taskEXIT_CRITICAL();
  return available;
}

static void publishShared(const uint8_t* packet, uint16_t length) {
  if (length > 136) return;
  uint8_t reply[138] = {'H', 2};
  memcpy(reply + 2, packet, length);
  sharedAt = millis();
  sharedReply = true;
  overlayStatus.write(reply, length + 2);
}

void publishBindingStatus(const uint8_t packet[20]) {
  if (!started) return;
  if (replyBindingViaOverlay) publishShared(packet, 20);
  else bindingStatus.write(packet, 20);
}

void publishBattery(uint8_t percent) {
  battery.write(percent);
  battery.notify(percent);
}

bool forgetHost() {
  if (!started) return false;
  ignoringLinks = true;
  Bluefruit.Advertising.restartOnDisconnect(false);
  Bluefruit.Advertising.stop();
  if (peer.handle != BLE_CONN_HANDLE_INVALID)
    sd_ble_gap_disconnect(peer.handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
  return true;
}

bool takeOverlayCommand(uint8_t packet[12], const Link& link) {
  taskENTER_CRITICAL();
  bool available = overlayPending && link.ready && overlayGeneration == link.generation;
  if (available) {
    memcpy(packet, overlayPacket, 12);
    sharedReply = false;
  }
  overlayPending = false;
  taskEXIT_CRITICAL();
  return available;
}

bool takeConfigCommand(uint8_t packet[20], const Link& link) {
  taskENTER_CRITICAL();
  bool available = configPending && link.connected && !ignoringLinks && !ownerUnreadable
                && hasOwner && peer.encryptedBond && !peer.rejected
                && acceptedGeneration == link.generation && configGeneration == link.generation
                && peer.generation == link.generation;
  if (available) memcpy(packet, configPacket, sizeof(configPacket));
  replyConfigViaOverlay = available && configViaOverlay;
  configPending = false;
  taskEXIT_CRITICAL();
  return available;
}

void publishConfigReply(const uint8_t* packet, uint16_t length) {
  if (replyConfigViaOverlay) publishShared(packet, length);
  else configReply.write(packet, length);
}

void publishOverlayStatus(const uint8_t packet[20]) {
  // The host waits 2200 ms and its last GATT read can take another 1500 ms.
  // A new H1 command releases this reply immediately in takeOverlayCommand.
  if (!started || (sharedReply && millis() - sharedAt < 4000)) return;
  sharedReply = false;
  overlayStatus.write(packet, 20);
}
