/*
 * Copyright (c) 2026 RAKwireless Technology Limited
 * Author: sercan.erat@rakwireless.com
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file RAKSystem.h
 * @brief RUI-compatible system API, reached as @c api.system.
 */

#ifndef __RAK_SYSTEM_H__
#define __RAK_SYSTEM_H__

#include <api/String.h>

#include <rak/RAKBattery.h>
#include <rak/RAKPword.h>
#include <rak/RAKSleep.h>
#include <rak/RAKTimer.h>

/**
 * @defgroup rak_system RAK System
 * @brief RUI-compatible system API.
 * @{
 */

namespace rak {

/**
 * @brief System functions, reached as @c api.system.
 *
 * The strings given to a @c set() method are kept in flash. A @c set() string
 * must be 1 to 32 printable ASCII characters.
 */
class RAKSystem {
public:
	/**
	 * @brief Firmware version, reached as @c firmwareVersion or @c firmwareVer.
	 */
	class firmwareVersion {
	public:
		/**
		 * @brief Returns the firmware version.
		 *
		 * @return The string last set, or
		 *         "ARDUINO_ZEPHYR_<kernel version>_<board>" if none was set.
		 */
		::arduino::String get();

		/**
		 * @brief Sets the firmware version.
		 *
		 * @param version New firmware version.
		 *
		 * @return @c true on success, @c false if @p version is invalid or
		 *         cannot be stored.
		 */
		bool set(::arduino::String version);
	};

	/**
	 * @brief AT command interface version, reached as @c cliVersion or
	 *        @c cliVer.
	 */
	class cliVersion {
	public:
		/**
		 * @brief Returns the CLI version.
		 *
		 * @return The string last set, or the RZI version if none was set.
		 */
		::arduino::String get();

		/**
		 * @brief Sets the CLI version.
		 *
		 * @param version New CLI version.
		 *
		 * @return @c true on success, @c false if @p version is invalid or
		 *         cannot be stored.
		 */
		bool set(::arduino::String version);
	};

	/**
	 * @brief API version, reached as @c apiVersion.
	 */
	class apiVersion {
	public:
		/**
		 * @brief Returns the API version.
		 *
		 * @return The Zephyr kernel version, for example "4.5.0".
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief Hardware model, reached as @c modelId or @c hwModel.
	 */
	class modelId {
	public:
		/**
		 * @brief Returns the model ID.
		 *
		 * @return The string last set, or the Zephyr board name, for example
		 *         "rak4631", if none was set.
		 */
		::arduino::String get();

		/**
		 * @brief Sets the model ID.
		 *
		 * @param model New model ID.
		 *
		 * @return @c true on success, @c false if @p model is invalid or
		 *         cannot be stored.
		 */
		bool set(::arduino::String model);
	};

	/**
	 * @brief Chip name, reached as @c chipId.
	 */
	class chipId {
	public:
		/**
		 * @brief Returns the chip ID.
		 *
		 * @return The Zephyr SoC name, for example "nrf52840".
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief Loader build version, reached as @c buildVersion.
	 */
	class buildVersion {
	public:
		/**
		 * @brief Returns the build version.
		 *
		 * @return The version extra/build.sh gave the loader, for example
		 *         "1.1.1-0.wip.261202t0832z+g75e0dfc3", or an empty string
		 *         if the loader was built without one.
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief Loader build time, reached as @c buildTime.
	 */
	class buildTime {
	public:
		/**
		 * @brief Returns the build time.
		 *
		 * @return The time the loader build was configured, in UTC, for
		 *         example "20261202-083215".
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief Zephyr repository version, reached as @c repoInfo.
	 */
	class repoInfo {
	public:
		/**
		 * @brief Returns the repository information.
		 *
		 * @return 'git describe' of the Zephyr tree, for example
		 *         "v4.4.0-19578-g1a2b3c4d5e6f".
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief RZI version, reached as @c rziVersion.
	 */
	class rziVersion {
	public:
		/**
		 * @brief Returns the RZI version.
		 *
		 * @return The RZI SDK version, for example "0.1.0".
		 */
		const ::arduino::String get();
	};

	/**
	 * @brief LoRaWAN stack version, reached as @c lorawanVersion.
	 */
	class lorawanVersion {
	public:
		/**
		 * @brief Returns the LoRaWAN stack version.
		 *
		 * @return RZI's LoRaWAN protocol version with the LoRa Basics Modem
		 *         version, for example "LoRaWAN 1.0.4 (LBM 4.9.0)", or an
		 *         empty string if the loader has no LoRaWAN stack.
		 */
		const ::arduino::String get();
	};

	/*
	 * Each alias is declared before the member that shares its class's
	 * name; after that member, the name no longer refers to the class.
	 */
	firmwareVersion firmwareVer;     /**< Alias of firmwareVersion. */
	firmwareVersion firmwareVersion; /**< Firmware version. */
	cliVersion cliVer;               /**< Alias of cliVersion. */
	cliVersion cliVersion;           /**< CLI version. */
	apiVersion apiVersion;           /**< API version. */
	modelId hwModel;                 /**< Alias of modelId. */
	modelId modelId;                 /**< Model ID. */
	chipId chipId;                   /**< Chip ID. */
	buildVersion buildVersion;       /**< Loader build version. */
	buildTime buildTime;             /**< Loader build time. */
	repoInfo repoInfo;               /**< Zephyr repository version. */
	rziVersion rziVersion;           /**< RZI version. */
	lorawanVersion lorawanVersion;   /**< LoRaWAN stack version. */
	RAKBattery bat;                  /**< Battery voltage. */
	RAKPword pword;                  /**< AT command port password. */
	RAKSleep sleep;                  /**< Sleep functions. */
	RAKTimer timer;                  /**< Timers. */

	/**
	 * @brief Resets the device; does not return.
	 *
	 * Call flush() on the serial ports first: the reset cuts off the output
	 * still being sent.
	 */
	void reboot();

	/**
	 * @brief Deletes every setting kept in flash, so that the defaults apply
	 *        again.
	 *
	 * These are the strings given to a @c set() method, the AT password, the
	 * values stored by AT commands, and the LoRaWAN keys and configuration.
	 * The LoRaWAN session ends first, which takes up to 10 seconds during a
	 * join or an uplink.
	 *
	 * @note Call reboot() afterwards: until then, the AT command service and
	 *       the LoRaWAN stack keep some of the old values in RAM.
	 */
	void restoreDefault();
};

} // namespace rak

/** @} */

#endif /* __RAK_SYSTEM_H__ */
