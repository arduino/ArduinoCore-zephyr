/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/shell/shell.h>
#include <zephyr/sys/util.h>

#include <rak/settings.h>

static int cmd_apiver(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_API_VERSION, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_buildtime(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_BUILD_TIME, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_buildver(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_BUILD_VERSION, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_cliver(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	if (argc == 1) {
		rak_setting_get(RAK_SETTING_CLI_VERSION, buf, sizeof(buf));
		shell_print(sh, "%s", buf);
		return 0;
	}

	if (rak_setting_set(RAK_SETTING_CLI_VERSION, argv[1]) != 0) {
		shell_error(sh, "Failed to set %s", argv[0]);
		return -ENOEXEC;
	}

	shell_print(sh, "OK");
	return 0;
}

static int cmd_firmwarever(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	if (argc == 1) {
		rak_setting_get(RAK_SETTING_FIRMWARE_VERSION, buf, sizeof(buf));
		shell_print(sh, "%s", buf);
		return 0;
	}

	if (rak_setting_set(RAK_SETTING_FIRMWARE_VERSION, argv[1]) != 0) {
		shell_error(sh, "Failed to set %s", argv[0]);
		return -ENOEXEC;
	}

	shell_print(sh, "OK");
	return 0;
}

static int cmd_hwid(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_CHIP_ID, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_hwmodel(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	if (argc == 1) {
		rak_setting_get(RAK_SETTING_MODEL_ID, buf, sizeof(buf));
		shell_print(sh, "%s", buf);
		return 0;
	}

	if (rak_setting_set(RAK_SETTING_MODEL_ID, argv[1]) != 0) {
		shell_error(sh, "Failed to set %s", argv[0]);
		return -ENOEXEC;
	}

	shell_print(sh, "OK");
	return 0;
}

static int cmd_info(const struct shell *sh, size_t argc, char **argv) {
	static const struct {
		const char *name;
		enum rak_setting id;
	} values[] = {
		{"firmwarever", RAK_SETTING_FIRMWARE_VERSION},
		{"cliver", RAK_SETTING_CLI_VERSION},
		{"apiver", RAK_SETTING_API_VERSION},
		{"hwmodel", RAK_SETTING_MODEL_ID},
		{"hwid", RAK_SETTING_CHIP_ID},
		{"buildver", RAK_SETTING_BUILD_VERSION},
		{"buildtime", RAK_SETTING_BUILD_TIME},
		{"repoinfo", RAK_SETTING_REPO_INFO},
		{"rziver", RAK_SETTING_RZI_VERSION},
		{"lorawanver", RAK_SETTING_LORAWAN_VERSION},
	};

	char buf[RAK_SETTING_MAX_LEN + 1];

	for (size_t i = 0; i < ARRAY_SIZE(values); i++) {
		rak_setting_get(values[i].id, buf, sizeof(buf));
		shell_print(sh, "%-11s %s", values[i].name, buf);
	}
	return 0;
}

static int cmd_lorawanver(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_LORAWAN_VERSION, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_repoinfo(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_REPO_INFO, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

static int cmd_rziver(const struct shell *sh, size_t argc, char **argv) {
	char buf[RAK_SETTING_MAX_LEN + 1];

	rak_setting_get(RAK_SETTING_RZI_VERSION, buf, sizeof(buf));
	shell_print(sh, "%s", buf);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
	sub_rui, SHELL_CMD(apiver, NULL, "Get the API version", cmd_apiver),
	SHELL_CMD(buildtime, NULL, "Get the build time", cmd_buildtime),
	SHELL_CMD(buildver, NULL, "Get the build version", cmd_buildver),
	SHELL_CMD_ARG(cliver, NULL, "Get or set the CLI version", cmd_cliver, 1, 1),
	SHELL_CMD_ARG(firmwarever, NULL, "Get or set the firmware version", cmd_firmwarever, 1, 1),
	SHELL_CMD(hwid, NULL, "Get the chip ID", cmd_hwid),
	SHELL_CMD_ARG(hwmodel, NULL, "Get or set the model ID", cmd_hwmodel, 1, 1),
	SHELL_CMD(info, NULL, "Get all values", cmd_info),
	SHELL_CMD(lorawanver, NULL, "Get the LoRaWAN version", cmd_lorawanver),
	SHELL_CMD(repoinfo, NULL, "Get the repo info", cmd_repoinfo),
	SHELL_CMD(rziver, NULL, "Get the RZI version", cmd_rziver), SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(rui, &sub_rui, "RUI API values", NULL);
