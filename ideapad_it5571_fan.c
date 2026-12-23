// SPDX-License-Identifier: GPL-2.0-only
/* Read-only fan speed monitoring for Lenovo laptops with an ITE IT5571 EC */
#include <linux/dmi.h>
#include <linux/hwmon.h>
#include <linux/io.h>
#include <linux/ioport.h>
#include <linux/module.h>
#include <linux/platform_device.h>

#define DRVNAME "ideapad_it5571_fan"

#define SIO_ADDR 0x4e
#define SIO_DATA 0x4f
#define SIO_CHIP_ID 0x20
#define SIO_I2EC_ADDR 0x2e
#define SIO_I2EC_DATA 0x2f
#define I2EC_ADDR_L 0x10
#define I2EC_ADDR_H 0x11
#define I2EC_DATA 0x12

#define CHIP_IT5571 0x5571
#define EC_REG_TACH(ch) (0x181e + 2 * (ch))

/* 60 s * (9.2 MHz EC clock / 128) / 2 pulses per revolution */
#define TACH_TO_RPM 2156250
#define TACH_STOPPED 0xffff

static struct platform_device *fan_pdev;

static u8 sio_read(u8 reg)
{
	outb(reg, SIO_ADDR);
	return inb(SIO_DATA);
}

static void i2ec_select(u8 reg)
{
	outb(SIO_I2EC_ADDR, SIO_ADDR);
	outb(reg, SIO_DATA);
	outb(SIO_I2EC_DATA, SIO_ADDR);
}

static u8 ec_read(u16 addr)
{
	i2ec_select(I2EC_ADDR_H);
	outb(addr >> 8, SIO_DATA);
	i2ec_select(I2EC_ADDR_L);
	outb(addr & 0xff, SIO_DATA);
	i2ec_select(I2EC_DATA);
	return inb(SIO_DATA);
}

/* The EC does not latch the two bytes, so retry until the high byte is stable */
static int tach_read(int channel)
{
	u16 reg = EC_REG_TACH(channel);
	u8 high, low;
	int tries;

	for (tries = 0; tries < 5; tries++) {
		high = ec_read(reg + 1);
		low = ec_read(reg);
		if (ec_read(reg + 1) == high)
			return high << 8 | low;
	}
	return -EAGAIN;
}

static int fan_read(struct device *dev, enum hwmon_sensor_types type, u32 attr,
		    int channel, long *val)
{
	int count;

	if (!request_muxed_region(SIO_ADDR, 2, DRVNAME))
		return -EBUSY;
	count = tach_read(channel);
	release_region(SIO_ADDR, 2);

	if (count < 0)
		return count;
	*val = count && count != TACH_STOPPED ? TACH_TO_RPM / count : 0;
	return 0;
}

static const struct hwmon_ops fan_ops = {
	.visible = 0444,
	.read = fan_read,
};

static const struct hwmon_channel_info * const fan_info[] = {
	HWMON_CHANNEL_INFO(fan, HWMON_F_INPUT, HWMON_F_INPUT),
	NULL
};

static const struct hwmon_chip_info fan_chip = {
	.ops = &fan_ops,
	.info = fan_info,
};

static int fan_probe(struct platform_device *pdev)
{
	struct device *hwmon;
	u16 id;

	if (!request_muxed_region(SIO_ADDR, 2, DRVNAME))
		return -EBUSY;
	id = sio_read(SIO_CHIP_ID) << 8 | sio_read(SIO_CHIP_ID + 1);
	release_region(SIO_ADDR, 2);

	if (id != CHIP_IT5571)
		return dev_err_probe(&pdev->dev, -ENODEV, "unexpected chip id %#06x\n", id);

	hwmon = devm_hwmon_device_register_with_info(&pdev->dev, DRVNAME, NULL,
						     &fan_chip, NULL);
	return PTR_ERR_OR_ZERO(hwmon);
}

static struct platform_driver fan_driver = {
	.driver = { .name = DRVNAME },
	.probe = fan_probe,
};

static const struct dmi_system_id fan_dmi[] = {
	{
		.matches = {
			DMI_EXACT_MATCH(DMI_SYS_VENDOR, "LENOVO"),
			DMI_EXACT_MATCH(DMI_PRODUCT_NAME, "83D2"),
		},
	},
	{
		/* Yoga Slim 7 14IMH9: same EC firmware interface, not tested */
		.matches = {
			DMI_EXACT_MATCH(DMI_SYS_VENDOR, "LENOVO"),
			DMI_EXACT_MATCH(DMI_PRODUCT_NAME, "83GM"),
		},
	},
	{ }
};
MODULE_DEVICE_TABLE(dmi, fan_dmi);

static int __init fan_init(void)
{
	int ret;

	if (!dmi_check_system(fan_dmi))
		return -ENODEV;

	ret = platform_driver_register(&fan_driver);
	if (ret)
		return ret;

	fan_pdev = platform_device_register_simple(DRVNAME, -1, NULL, 0);
	if (IS_ERR(fan_pdev)) {
		platform_driver_unregister(&fan_driver);
		return PTR_ERR(fan_pdev);
	}
	return 0;
}

static void __exit fan_exit(void)
{
	platform_device_unregister(fan_pdev);
	platform_driver_unregister(&fan_driver);
}

module_init(fan_init);
module_exit(fan_exit);
MODULE_DESCRIPTION("Fan speed monitor for Lenovo laptops with an ITE IT5571 EC");
MODULE_LICENSE("GPL");
