/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MT6797_WLAN_FIRMWARE_PREPARE_H
#define MT6797_WLAN_FIRMWARE_PREPARE_H

#include <linux/device.h>

#include "image-plan.h"

#define MT6797_WLAN_FIRMWARE_NAME "mediatek/mt6797/WIFI_RAM_CODE_6797"

struct mt6797_wlan_firmware;

struct mt6797_wlan_firmware_summary {
	unsigned int sections;
	unsigned int ordinary_sections;
	unsigned int emi_sections;
	size_t ordinary_bytes;
	size_t emi_bytes;
};

struct mt6797_wlan_emi_copy_result {
	unsigned int sections;
	size_t bytes;
};

struct mt6797_wlan_ordinary_result {
	unsigned int sections;
	size_t bytes;
	unsigned int failed_index;
	unsigned int firmware_status;
	size_t partial_submitted;
};

struct mt6797_hif;

/* Preparation alone is passive. The returned object owns immutable firmware
 * bytes and its complete plan until release. No hardware admission or
 * executable section view is exposed by preparation. An effectful caller
 * retains it until quiescence is proved.
 */
int mt6797_wlan_firmware_prepare(struct device *dev,
				 struct mt6797_wlan_firmware **out);
int mt6797_wlan_firmware_describe(const struct mt6797_wlan_firmware *image,
				  unsigned int index,
				  struct mt6797_plan_section *section);
int mt6797_wlan_firmware_summary(const struct mt6797_wlan_firmware *image,
				 struct mt6797_wlan_firmware_summary *summary);
/* The caller must hold the powered CONSYS/EMI owner and a writable WLAN
 * window throughout this call. Every callback may have a partial effect;
 * neither failure nor success permits replay or firmware START. No physical
 * destination or protection control is exposed by the image object.
 */
int mt6797_wlan_firmware_copy_emi(const struct mt6797_wlan_firmware *image,
				  int (*copy)(void *owner, unsigned int index,
					      u32 offset, const u8 *data, size_t bytes),
				  void *owner,
				  struct mt6797_wlan_emi_copy_result *result);
/* Submit exactly the two validated ordinary sections through the owned HIF.
 * Every CONFIG and PDA action may be partial; failure poisons the transaction.
 * Success reports submission only, not firmware execution or permission to
 * release the image, HIF or shared CONSYS resources.
 */
int mt6797_wlan_firmware_submit_ordinary(const struct mt6797_wlan_firmware *image,
					 struct mt6797_hif *hif,
					 struct mt6797_wlan_ordinary_result *result);
void mt6797_wlan_firmware_release(struct mt6797_wlan_firmware *image);

#endif
