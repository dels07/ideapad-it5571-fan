# ideapad-it5571-fan

Read-only Linux hwmon driver for the fan speeds of Lenovo laptops that have an ITE IT5571 embedded controller and no fan field in their ACPI tables. The in-kernel `yogafan` and `lenovo-wmi-other` drivers find no fans on these models.

```
$ sensors ideapad_it5571_fan-isa-0000
ideapad_it5571_fan-isa-0000
Adapter: ISA adapter
fan1:        3242 RPM
fan2:        3185 RPM
```

## Models

| Model | Product name | Status |
|---|---|---|
| IdeaPad Pro 5 14IMH9 | 83D2 | Works (BIOS N8CN38WW) |
| Yoga Slim 7 14IMH9 | 83GM | Not tested. Its DSDT has the same EC interface, but the chip is not confirmed. |

`cat /sys/class/dmi/id/product_name` prints your product name. The driver loads only on the models above, and it registers no sensor if the chip ID is not 0x5571.

## Install

You need DKMS and the headers for your kernel. Kernels built with clang, such as XanMod, also need `clang`, `lld` and `llvm`.

```bash
sudo apt install dkms lm-sensors
git clone https://github.com/dels07/ideapad-it5571-fan
sudo dkms add ./ideapad-it5571-fan
sudo dkms install ideapad-it5571-fan/1.0
sudo modprobe ideapad_it5571_fan
sensors
```

It loads by itself on later boots. With Secure Boot on, you must enroll the DKMS signing key first.

If `sensors` shows no fans, look for `unexpected chip id` in `sudo dmesg`.

## Remove

```bash
sudo modprobe -r ideapad_it5571_fan
sudo dkms remove ideapad-it5571-fan/1.0 --all
sudo rm -r /usr/src/ideapad-it5571-fan-1.0
```

## How it works

The driver reads the EC's tachometer registers (0x181E-0x1821) through the chip's I2EC interface on I/O ports 0x4E and 0x4F.

`RPM = 2156250 / count`, from the IT5570 datasheet formula with a 9.2 MHz EC clock and 2 pulses per revolution.

It writes only to the index registers that select which address to read. It cannot control the fans.

## Limits

- The IT5570 datasheet does not guarantee correct tachometer reads through I2EC. The driver reads the high byte twice and retries if it changed.
- I have not compared the RPM values with an external tachometer.
- I have not tested suspend and resume.
- I don't know which fan is `fan1` and which is `fan2` inside the laptop.

I wrote this driver with an AI assistant (Claude Code) and tested it on my own 83D2.

## License

GPL-2.0-only
