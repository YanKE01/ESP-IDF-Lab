| Supported Targets | ESP32-P4 |
| ----------------- | -------- |

# USB Dual Port Example: Full-Speed Host + High-Speed Device

(See the README.md file in the upper level 'examples' directory for more information about examples.)

ESP32-P4 has two independent USB-OTG controllers. This example runs both at the same time:

| Controller            | PHY                 | Role in this example | Stack                          |
| --------------------- | ------------------- | -------------------- | ------------------------------ |
| USB-OTG 1.1 (FS)      | internal FSLS PHY   | **USB Host**         | `espressif/usb` (USB Host Lib) |
| USB-OTG 2.0 (HS)      | internal UTMI PHY   | **USB Device**       | `espressif/esp_tinyusb`        |

- **FS port – Host**: the USB Host Library is installed only on the FS controller via
  `usb_host_config_t.peripheral_map = BIT1` (on ESP32-P4 peripheral 0 = HS, peripheral 1 = FS).
  A small client opens every device that is attached (hubs are supported) and prints its device,
  configuration and string descriptors. Low-speed and full-speed devices are supported on this port.
- **HS port – Device**: TinyUSB is installed on `TINYUSB_PORT_HIGH_SPEED_0` and enumerates as a
  CDC-ACM (virtual serial port) device that echoes back whatever it receives.

## How to use example

### Hardware Required

We tested this example on the ESP32-P4-Function-EV-Board.

- An ESP32-P4 board that exposes both USB ports:
  - **USB 2.0 HS (OTG)** port → connect to a PC (the device side).
  - **USB 1.1 FS** port (on ESP32-P4 the dedicated FS D-/D+ pins are GPIO26/GPIO27; check your
    board schematic) → connect a USB device such as a flash drive, mouse or keyboard (the host side).
    The board must provide 5 V VBUS on this connector for the attached device.
- A separate UART/USB-Serial-JTAG connection for flashing and the log console.

### Configure the project

The defaults in `sdkconfig.defaults` are sufficient. Optional:

```
idf.py menuconfig
```

- `Component config → TinyUSB Stack` for CDC-ACM buffer sizes / descriptors.
- `Component config → USB-OTG` for USB Host Library options (hubs, enumeration, etc.).

### Build and Flash

```
idf.py set-target esp32p4
idf.py -p PORT flash monitor
```

(To exit the serial monitor, type ``Ctrl-]``.)

## Example Output

After boot, both ports are started:

```
I (xxx) example: ESP32-P4 dual USB: FS port = Host, HS port = Device
I (xxx) hs_device: TinyUSB CDC-ACM device started on HS port
I (xxx) fs_host: USB Host installed on FS port: ESP_OK
I (xxx) example: Both USB ports running
I (xxx) fs_host: Client registered, waiting for devices on the FS port...
```

Plug the HS port into a PC. A new serial port (`/dev/ttyACM*` on Linux, `COMx` on Windows) appears:

```
I (xxx) hs_device: [HS device] Attached to host
I (xxx) hs_device: [HS device] CDC0 line state: DTR=1 RTS=1
I (xxx) hs_device: [HS device] CDC0 received 5 bytes
```

Anything written to that serial port is echoed back. You can verify it enumerated at High-Speed
with `lsusb -t` (`480M`).

Plug a USB device into the FS port:

```
I (xxx) fs_host: [FS host] New device connected
I (xxx) fs_host: Device address 1, Full speed
*** Device descriptor ***
bLength 18
bDescriptorType 1
bcdUSB 2.00
...
I (xxx) fs_host: [FS host] Device disconnected
```

## Troubleshooting

- **Nothing happens when a device is attached to the FS port**: check that VBUS (5 V) is supplied
  on the FS connector and that D+/D- are wired to the FS pins of ESP32-P4.
- **High-speed devices attached to the FS port** fall back to full speed; this is expected since the
  FS controller only supports low/full speed.
- **The PC does not see the CDC device**: make sure the cable is connected to the HS (USB 2.0 OTG)
  connector and not to the USB-Serial-JTAG or FS connector.
