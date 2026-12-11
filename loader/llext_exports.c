/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <strings.h>
#include <zephyr/llext/symbol.h>
#include <zephyr/usb/usb_device.h>
#include <zephyr/retention/bootmode.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <zephyr/kernel.h>
#include <time.h>
#include <sys/time.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#if defined(CONFIG_MBEDTLS)
#include <mbedtls/memory_buffer_alloc.h>
#include <mbedtls/debug.h>
#endif

#include "../cores/arduino/zephyr_sketch_header.h"
#include "loader.h"

#define FORCE_EXPORT_SYM(name)                                                                     \
	extern void name(void);                                                                        \
	EXPORT_SYMBOL(name);

/*
 * Libc functions are exported with a __real_ prefix so that the sketch
 * core can provide long-call trampolines under the original names.
 * This avoids R_ARM_THM_JUMP24 / R_ARM_THM_CALL relocations that would
 * fail when the LLEXT is loaded in a different memory region (>16 MB away).
 */
#define EXPORT_LIBC_SYM(name) EXPORT_SYMBOL_NAMED(name, __real_##name)

/*
 * ARM RTABI __aeabi_* functions need naked assembly trampolines to avoid
 * corrupting argument registers with standard C function prologue/epilogue.
 */
#define EXPORT_AEABI_SYM(name)                                                                     \
	extern void name(void);                                                                        \
	EXPORT_LIBC_SYM(name)

// string.h
EXPORT_LIBC_SYM(memcpy);
EXPORT_LIBC_SYM(memmove);
EXPORT_LIBC_SYM(strrchr);
EXPORT_LIBC_SYM(strstr);
EXPORT_LIBC_SYM(strncmp);
EXPORT_LIBC_SYM(strncpy);
EXPORT_LIBC_SYM(strcasecmp);
EXPORT_LIBC_SYM(strncasecmp);
EXPORT_LIBC_SYM(strcmp);
EXPORT_LIBC_SYM(strlen);
EXPORT_LIBC_SYM(strnlen);
EXPORT_LIBC_SYM(strchr);
EXPORT_LIBC_SYM(strcat);
EXPORT_LIBC_SYM(strcpy);
EXPORT_LIBC_SYM(memcmp);
EXPORT_LIBC_SYM(memset);
EXPORT_LIBC_SYM(strtok);
EXPORT_LIBC_SYM(memchr);
EXPORT_LIBC_SYM(strdup);
EXPORT_LIBC_SYM(memmem);

#ifdef CONFIG_RAK_EXPORT_LIBC_EXTRAS
// XSI strerror_r: hoisted into the firmware so std::error_code/system_error in
// network/TLS sketches import it instead of bundling _strerror_r per sketch.
extern int __xpg_strerror_r(int, char *, size_t);
EXPORT_LIBC_SYM(__xpg_strerror_r);
#endif

// stdlib.h
EXPORT_LIBC_SYM(malloc);
EXPORT_LIBC_SYM(realloc);
EXPORT_LIBC_SYM(calloc);
EXPORT_LIBC_SYM(free);
EXPORT_LIBC_SYM(rand);
EXPORT_LIBC_SYM(srand);
EXPORT_LIBC_SYM(random);
EXPORT_LIBC_SYM(srandom);
EXPORT_LIBC_SYM(strtod);
EXPORT_LIBC_SYM(strtol);
EXPORT_LIBC_SYM(strtoul);
EXPORT_LIBC_SYM(atoi);
EXPORT_LIBC_SYM(atof);
EXPORT_LIBC_SYM(atol);
EXPORT_LIBC_SYM(abort);
EXPORT_LIBC_SYM(exit);
EXPORT_LIBC_SYM(atexit);
extern void _exit(int);
EXPORT_LIBC_SYM(_exit);

// ctype.h
EXPORT_LIBC_SYM(isspace);
EXPORT_LIBC_SYM(isalnum);
EXPORT_LIBC_SYM(tolower);
EXPORT_LIBC_SYM(toupper);
EXPORT_LIBC_SYM(isalpha);
EXPORT_LIBC_SYM(iscntrl);
EXPORT_LIBC_SYM(isdigit);
EXPORT_LIBC_SYM(isgraph);
EXPORT_LIBC_SYM(isprint);
EXPORT_LIBC_SYM(isupper);
EXPORT_LIBC_SYM(islower);
EXPORT_LIBC_SYM(isxdigit);

#ifdef CONFIG_RAK_EXPORT_MATH
// math.h
EXPORT_LIBC_SYM(acos);
EXPORT_LIBC_SYM(acosf);
EXPORT_LIBC_SYM(asin);
EXPORT_LIBC_SYM(asinf);
EXPORT_LIBC_SYM(atan);
EXPORT_LIBC_SYM(atan2);
EXPORT_LIBC_SYM(atan2f);
EXPORT_LIBC_SYM(atanf);
EXPORT_LIBC_SYM(cos);
EXPORT_LIBC_SYM(cosf);
EXPORT_LIBC_SYM(exp);
EXPORT_LIBC_SYM(exp2);
EXPORT_LIBC_SYM(fmod);
EXPORT_LIBC_SYM(log);
EXPORT_LIBC_SYM(logf);
EXPORT_LIBC_SYM(log2);
EXPORT_LIBC_SYM(log10);
EXPORT_LIBC_SYM(pow);
EXPORT_LIBC_SYM(sin);
EXPORT_LIBC_SYM(sinf);
EXPORT_LIBC_SYM(sqrt);
EXPORT_LIBC_SYM(sqrtf);
EXPORT_LIBC_SYM(tan);
EXPORT_LIBC_SYM(tanf);
EXPORT_LIBC_SYM(ldexp);
#endif

// stdio.h
EXPORT_LIBC_SYM(puts);
EXPORT_LIBC_SYM(putchar);
#if !defined(CONFIG_PICOLIBC) || defined(CONFIG_PICOLIBC_IO_FLOAT)
EXPORT_LIBC_SYM(vsnprintf);
#endif

EXPORT_SYMBOL(k_malloc);
EXPORT_SYMBOL(k_free);
EXPORT_SYMBOL(k_sched_lock);
EXPORT_SYMBOL(k_sched_unlock);
EXPORT_SYMBOL(k_msgq_init);
EXPORT_SYMBOL(k_msgq_put);
EXPORT_SYMBOL(k_msgq_get);
EXPORT_SYMBOL(k_msgq_num_used_get);
EXPORT_SYMBOL(k_sys_work_q);
EXPORT_SYMBOL(k_mem_slab_init);
EXPORT_SYMBOL(k_mem_slab_free);
EXPORT_SYMBOL(k_mem_slab_alloc);

#if defined(CONFIG_PINCTRL)
EXPORT_SYMBOL(pinctrl_lookup_state);
EXPORT_SYMBOL(pinctrl_configure_pins);
#endif

#if defined(CONFIG_PM_DEVICE)
EXPORT_SYMBOL(pm_device_action_run);
#endif

#if CONFIG_LOG
EXPORT_SYMBOL(z_log_msg_runtime_vcreate);
FORCE_EXPORT_SYM(log_const_sketch)
#endif

#if defined(CONFIG_LOG_RUNTIME_FILTERING)
FORCE_EXPORT_SYM(log_dynamic_sketch)
#endif

#if defined(CONFIG_NETWORKING)
FORCE_EXPORT_SYM(net_if_init);
FORCE_EXPORT_SYM(net_if_foreach);
FORCE_EXPORT_SYM(net_if_down);
FORCE_EXPORT_SYM(net_if_up);
FORCE_EXPORT_SYM(net_if_get_by_iface);
#if defined(CONFIG_NET_IPV4)
FORCE_EXPORT_SYM(net_if_ipv4_maddr_add);
FORCE_EXPORT_SYM(net_if_ipv4_maddr_join);
FORCE_EXPORT_SYM(net_if_ipv4_set_gw);
FORCE_EXPORT_SYM(net_if_ipv4_addr_add);
FORCE_EXPORT_SYM(net_if_ipv4_set_netmask_by_addr);
#endif
FORCE_EXPORT_SYM(net_if_lookup_by_dev);
FORCE_EXPORT_SYM(net_if_get_first_ethernet);
#endif

#if defined(CONFIG_NET_L2_ETHERNET)
FORCE_EXPORT_SYM(_net_l2_ETHERNET);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_ETHERNET_SET_MAC_ADDRESS);
#endif

#if defined(CONFIG_NET_DHCPV4)
FORCE_EXPORT_SYM(net_dhcpv4_start);
FORCE_EXPORT_SYM(net_dhcpv4_restart);
FORCE_EXPORT_SYM(net_dhcpv4_stop);
#if defined(CONFIG_NET_DHCPV4_OPTION_CALLBACKS)
FORCE_EXPORT_SYM(net_dhcpv4_add_option_callback);
#endif
#endif

#if defined(CONFIG_NET_DHCPV4_SERVER)
FORCE_EXPORT_SYM(net_dhcpv4_server_start);
#endif

#if defined(CONFIG_NET_MGMT_EVENT)
FORCE_EXPORT_SYM(net_mgmt_add_event_callback);
FORCE_EXPORT_SYM(net_mgmt_event_wait_on_iface);
FORCE_EXPORT_SYM(net_mgmt_del_event_callback);
#endif

#if defined(CONFIG_MBEDTLS)
#if defined(CONFIG_TLS_CREDENTIALS)
FORCE_EXPORT_SYM(tls_credential_add);
FORCE_EXPORT_SYM(tls_credential_get);
FORCE_EXPORT_SYM(tls_credential_delete);
#endif
#if !defined(CONFIG_MBEDTLS_INIT)
EXPORT_SYMBOL(mbedtls_memory_buffer_alloc_init);
#endif
#if defined(CONFIG_MBEDTLS_DEBUG)
EXPORT_SYMBOL(mbedtls_debug_set_threshold);
#endif
#if defined(CONFIG_MBEDTLS_PSA_CRYPTO_CLIENT)
EXPORT_SYMBOL(psa_crypto_init);
#endif
#endif

#if defined(CONFIG_WIFI)
FORCE_EXPORT_SYM(net_if_get_wifi_sta);
FORCE_EXPORT_SYM(net_if_get_wifi_sap);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_CONNECT);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_SCAN);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_IFACE_STATUS);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_AP_ENABLE);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_DISCONNECT);
FORCE_EXPORT_SYM(net_mgmt_NET_REQUEST_WIFI_VERSION);
#endif

#if defined(CONFIG_NET_BUF)
/*
 * Generic network buffer API, used by every subsystem that hands net_bufs to a sketch
 * (BT HCI raw, USB device stack next control transfers, ...). The net_buf_add_*(),
 * net_buf_pull_*() and net_buf_remove_*() helpers are static inline wrappers of these.
 */
#if defined(CONFIG_NET_BUF_LOG)
FORCE_EXPORT_SYM(net_buf_unref_debug);
#else
FORCE_EXPORT_SYM(net_buf_unref);
#endif
FORCE_EXPORT_SYM(net_buf_ref);
FORCE_EXPORT_SYM(net_buf_reset);
FORCE_EXPORT_SYM(net_buf_simple_reserve);
FORCE_EXPORT_SYM(net_buf_simple_add);
FORCE_EXPORT_SYM(net_buf_simple_add_mem);
FORCE_EXPORT_SYM(net_buf_simple_add_u8);
FORCE_EXPORT_SYM(net_buf_simple_add_le16);
FORCE_EXPORT_SYM(net_buf_simple_add_be16);
FORCE_EXPORT_SYM(net_buf_simple_add_le32);
FORCE_EXPORT_SYM(net_buf_simple_add_be32);
FORCE_EXPORT_SYM(net_buf_simple_pull);
FORCE_EXPORT_SYM(net_buf_simple_pull_mem);
FORCE_EXPORT_SYM(net_buf_simple_pull_u8);
FORCE_EXPORT_SYM(net_buf_simple_pull_le16);
FORCE_EXPORT_SYM(net_buf_simple_pull_be16);
FORCE_EXPORT_SYM(net_buf_simple_pull_le32);
FORCE_EXPORT_SYM(net_buf_simple_pull_be32);
FORCE_EXPORT_SYM(net_buf_simple_push);
FORCE_EXPORT_SYM(net_buf_simple_push_mem);
FORCE_EXPORT_SYM(net_buf_simple_push_u8);
FORCE_EXPORT_SYM(net_buf_simple_remove_mem);
#endif

#if defined(CONFIG_BT_HCI_RAW)
FORCE_EXPORT_SYM(bt_enable_raw);
FORCE_EXPORT_SYM(bt_send);
FORCE_EXPORT_SYM(bt_buf_get_tx);
#if defined(CONFIG_BT_HCI_SETUP)
FORCE_EXPORT_SYM(bt_h4_vnd_setup);
#endif
#if defined(CONFIG_CYW4343W_MURATA_1DX)
FORCE_EXPORT_SYM(brcm_patchram_buf);
FORCE_EXPORT_SYM(brcm_patch_ram_length);
#endif
#if defined(CONFIG_BT_LL_SW_SPLIT)
FORCE_EXPORT_SYM(bt_ctlr_set_public_addr);
#endif
#endif

#if defined(CONFIG_STACK_CANARIES)
FORCE_EXPORT_SYM(__stack_chk_guard);
FORCE_EXPORT_SYM(__stack_chk_fail);
/*
 * Required by __stack_chk_init(). Exported under __real_ so the
 * llext_wrappers.c trampoline can import it; declared locally instead of
 * including <zephyr/posix/unistd.h> to avoid clashing with other
 * prototypes already visible in this file.
 */
extern int getentropy(void *buffer, size_t length);
EXPORT_SYMBOL_NAMED(getentropy, __real_getentropy);
#endif

#if defined(CONFIG_VIDEO)
FORCE_EXPORT_SYM(video_buffer_aligned_alloc);
FORCE_EXPORT_SYM(video_buffer_alloc);
FORCE_EXPORT_SYM(video_buffer_release);
FORCE_EXPORT_SYM(video_import_buffer);
FORCE_EXPORT_SYM(video_set_ctrl);
FORCE_EXPORT_SYM(video_enqueue);
FORCE_EXPORT_SYM(video_dequeue);
FORCE_EXPORT_SYM(video_set_format);
FORCE_EXPORT_SYM(video_get_caps);
FORCE_EXPORT_SYM(video_stream_start);
FORCE_EXPORT_SYM(video_stream_stop);
#endif

#if defined(CONFIG_INPUT)
FORCE_EXPORT_SYM(zephyr_input_register_callback);
#endif

#if defined(CONFIG_SHARED_MULTI_HEAP)
FORCE_EXPORT_SYM(shared_multi_heap_aligned_alloc);
FORCE_EXPORT_SYM(shared_multi_heap_free);
#endif

#if defined(CONFIG_STM32_BACKUP_PROTECTION)
FORCE_EXPORT_SYM(stm32_backup_domain_enable_access);
FORCE_EXPORT_SYM(stm32_backup_domain_disable_access);
#endif

#if defined(CONFIG_NET_SOCKETS)
FORCE_EXPORT_SYM(getaddrinfo);
FORCE_EXPORT_SYM(freeaddrinfo)
FORCE_EXPORT_SYM(socket);
FORCE_EXPORT_SYM(connect);
FORCE_EXPORT_SYM(send);
FORCE_EXPORT_SYM(recv);
FORCE_EXPORT_SYM(open);
FORCE_EXPORT_SYM(close);
FORCE_EXPORT_SYM(accept);
FORCE_EXPORT_SYM(bind);
FORCE_EXPORT_SYM(listen);
FORCE_EXPORT_SYM(inet_pton);
FORCE_EXPORT_SYM(sendto);
FORCE_EXPORT_SYM(recvfrom);
FORCE_EXPORT_SYM(setsockopt);
FORCE_EXPORT_SYM(getpeername);
FORCE_EXPORT_SYM(inet_ntop);
#endif

#if defined(CONFIG_CDC_ACM_DTE_RATE_CALLBACK_SUPPORT)
FORCE_EXPORT_SYM(cdc_acm_dte_rate_callback_set);
#endif

#if defined(CONFIG_USB_DEVICE_STACK_NEXT)
FORCE_EXPORT_SYM(usbd_init);
FORCE_EXPORT_SYM(usbd_add_descriptor);
FORCE_EXPORT_SYM(usbd_device_set_bcd_usb);
FORCE_EXPORT_SYM(usbd_msg_register_cb);
FORCE_EXPORT_SYM(usbd_device_set_code_triple);
FORCE_EXPORT_SYM(usbd_register_all_classes);
FORCE_EXPORT_SYM(usbd_register_class);
FORCE_EXPORT_SYM(usbd_add_configuration);
FORCE_EXPORT_SYM(usbd_caps_speed);
FORCE_EXPORT_SYM(usbd_can_detect_vbus);
FORCE_EXPORT_SYM(usbd_enable);
FORCE_EXPORT_SYM(usbd_disable);
FORCE_EXPORT_SYM(usbd_device_register_vreq);
FORCE_EXPORT_SYM(usbd_ep_ctrl_data_in_alloc);
#endif

#if defined(CONFIG_SHARED_MULTI_HEAP)
FORCE_EXPORT_SYM(shared_multi_heap_alloc);
#endif

EXPORT_SYMBOL(k_timer_init);
EXPORT_SYMBOL(k_fatal_halt);
EXPORT_SYMBOL(k_work_init);
EXPORT_SYMBOL(k_work_schedule);
EXPORT_SYMBOL(k_work_init_delayable);
EXPORT_SYMBOL(k_work_schedule_for_queue);
EXPORT_SYMBOL(k_work_reschedule_for_queue);
EXPORT_SYMBOL(k_work_queue_start);
EXPORT_SYMBOL(k_work_submit_to_queue);
EXPORT_SYMBOL(k_work_cancel);
EXPORT_SYMBOL(k_work_cancel_delayable);
// FORCE_EXPORT_SYM(k_timer_user_data_set);
// FORCE_EXPORT_SYM(k_timer_start);

EXPORT_SYMBOL(time);

#ifdef CONFIG_XSI_SINGLE_PROCESS
// Required by time()
EXPORT_LIBC_SYM(gettimeofday);
#endif

EXPORT_SYMBOL(sys_clock_settime);

#ifdef CONFIG_RAK_EXPORT_LIBC_EXTRAS
EXPORT_SYMBOL(mktime);
#endif
EXPORT_SYMBOL(gmtime);

#if !defined(CONFIG_PICOLIBC) || defined(CONFIG_PICOLIBC_IO_FLOAT)
/*
 * Export the v* forms under __real_ names. The sketch core (llext_wrappers.c)
 * defines strong printf/sprintf/snprintf/sscanf trampolines that forward here,
 * which keeps picolibc's vfscanf/vfprintf and the __atod_engine/__atof_engine
 * float helpers out of the sketch llext. vsnprintf is already exported above.
 */
EXPORT_LIBC_SYM(vprintf);
EXPORT_LIBC_SYM(vsprintf);
EXPORT_LIBC_SYM(vsscanf);
#endif
EXPORT_SYMBOL(cbvprintf);
FORCE_EXPORT_SYM(__assert_no_args);
EXPORT_SYMBOL(stdin);
EXPORT_SYMBOL(stdout);
EXPORT_SYMBOL(stderr);

#ifdef CONFIG_ARM
/* ARM compiler ABI helpers: exported as __real_##name for VN() trampolines in llext_wrappers.c */
/* thread pointer access */
EXPORT_AEABI_SYM(__aeabi_read_tp);
/* double arithmetic */
EXPORT_AEABI_SYM(__aeabi_dadd);
EXPORT_AEABI_SYM(__aeabi_dsub);
EXPORT_AEABI_SYM(__aeabi_dmul);
EXPORT_AEABI_SYM(__aeabi_ddiv);
/* double comparisons */
EXPORT_AEABI_SYM(__aeabi_dcmpeq);
EXPORT_AEABI_SYM(__aeabi_dcmplt);
EXPORT_AEABI_SYM(__aeabi_dcmple);
EXPORT_AEABI_SYM(__aeabi_dcmpgt);
EXPORT_AEABI_SYM(__aeabi_dcmpge);
EXPORT_AEABI_SYM(__aeabi_dcmpun);
/* float arithmetic */
EXPORT_AEABI_SYM(__aeabi_fadd);
EXPORT_AEABI_SYM(__aeabi_fsub);
EXPORT_AEABI_SYM(__aeabi_fmul);
EXPORT_AEABI_SYM(__aeabi_fdiv);
/* float comparisons */
EXPORT_AEABI_SYM(__aeabi_fcmpeq);
EXPORT_AEABI_SYM(__aeabi_fcmplt);
EXPORT_AEABI_SYM(__aeabi_fcmple);
EXPORT_AEABI_SYM(__aeabi_fcmpgt);
EXPORT_AEABI_SYM(__aeabi_fcmpge);
EXPORT_AEABI_SYM(__aeabi_fcmpun);
/* double <-> integer conversions */
EXPORT_AEABI_SYM(__aeabi_d2iz);
EXPORT_AEABI_SYM(__aeabi_d2uiz);
EXPORT_AEABI_SYM(__aeabi_d2lz);
EXPORT_AEABI_SYM(__aeabi_d2ulz);
EXPORT_AEABI_SYM(__aeabi_i2d);
EXPORT_AEABI_SYM(__aeabi_ui2d);
EXPORT_AEABI_SYM(__aeabi_l2d);
EXPORT_AEABI_SYM(__aeabi_ul2d);
/* float <-> double / integer conversions */
EXPORT_AEABI_SYM(__aeabi_d2f);
EXPORT_AEABI_SYM(__aeabi_f2d);
EXPORT_AEABI_SYM(__aeabi_i2f);
EXPORT_AEABI_SYM(__aeabi_ui2f);
EXPORT_AEABI_SYM(__aeabi_f2iz);
EXPORT_AEABI_SYM(__aeabi_f2uiz);
EXPORT_AEABI_SYM(__aeabi_l2f);
EXPORT_AEABI_SYM(__aeabi_ul2f);
/* integer division */
EXPORT_AEABI_SYM(__aeabi_idiv);
EXPORT_AEABI_SYM(__aeabi_uidiv);
EXPORT_AEABI_SYM(__aeabi_idivmod);
EXPORT_AEABI_SYM(__aeabi_uidivmod);
EXPORT_AEABI_SYM(__aeabi_ldivmod);
EXPORT_AEABI_SYM(__aeabi_uldivmod);

#if defined(__ARM_ARCH_6M__) || (defined(__ARM_ARCH) && __ARM_ARCH < 7)
/*
 * Thumb1 switch-dispatch helpers.
 */
EXPORT_AEABI_SYM(__gnu_thumb1_case_uqi);
EXPORT_AEABI_SYM(__gnu_thumb1_case_sqi);
EXPORT_AEABI_SYM(__gnu_thumb1_case_uhi);
EXPORT_AEABI_SYM(__gnu_thumb1_case_shi);
EXPORT_AEABI_SYM(__gnu_thumb1_case_si);
#endif
#endif

#if defined(CONFIG_CPP)
FORCE_EXPORT_SYM(__cxa_pure_virtual);
#endif

#if defined(CONFIG_ARCH_POSIX) && defined(CONFIG_PICOLIBC) && !defined(CONFIG_LIBC_ERRNO)
/* errno accessor of the Zephyr SDK libstdc++ used by native_sim sketches */
EXPORT_SYMBOL(z_errno_wrap);
#endif

#if defined(CONFIG_ARCH_POSIX)
/* irq_lock()/irq_unlock(), and so k_spin_lock(), inline calls to these */
EXPORT_SYMBOL(posix_irq_lock);
EXPORT_SYMBOL(posix_irq_unlock);
#endif

#if defined(CONFIG_BOARD_ARDUINO_UNO_Q) || defined(CONFIG_BOARD_ARDUINO_VENTUNO_Q)
FORCE_EXPORT_SYM(matrixBegin);
FORCE_EXPORT_SYM(matrixWrite);
FORCE_EXPORT_SYM(matrixPlay);
FORCE_EXPORT_SYM(matrixGrayscaleWrite);
FORCE_EXPORT_SYM(matrixSetGrayscaleBits);
FORCE_EXPORT_SYM(matrixEnd);
#endif

#if defined(CONFIG_FLASH)
FORCE_EXPORT_SYM(flash_area_open);
FORCE_EXPORT_SYM(flash_area_read);
FORCE_EXPORT_SYM(flash_area_write);
FORCE_EXPORT_SYM(flash_area_erase);
FORCE_EXPORT_SYM(flash_area_erased_val);
FORCE_EXPORT_SYM(flash_area_align);
#endif

#if defined(CONFIG_FILE_SYSTEM)
FORCE_EXPORT_SYM(fs_open);
FORCE_EXPORT_SYM(fs_close);
FORCE_EXPORT_SYM(fs_unlink);
FORCE_EXPORT_SYM(fs_rename);
FORCE_EXPORT_SYM(fs_read);
FORCE_EXPORT_SYM(fs_write);
FORCE_EXPORT_SYM(fs_seek);
FORCE_EXPORT_SYM(fs_tell);
FORCE_EXPORT_SYM(fs_truncate);
FORCE_EXPORT_SYM(fs_sync);
FORCE_EXPORT_SYM(fs_mkdir);
FORCE_EXPORT_SYM(fs_opendir);
FORCE_EXPORT_SYM(fs_readdir);
FORCE_EXPORT_SYM(fs_closedir);
FORCE_EXPORT_SYM(fs_mount);
FORCE_EXPORT_SYM(fs_unmount);
FORCE_EXPORT_SYM(fs_readmount);
FORCE_EXPORT_SYM(fs_stat);
FORCE_EXPORT_SYM(fs_statvfs);
#if defined(CONFIG_FILE_SYSTEM_MKFS)
FORCE_EXPORT_SYM(fs_mkfs);
#endif
FORCE_EXPORT_SYM(fs_register);
FORCE_EXPORT_SYM(fs_unregister);
#endif

#if defined(CONFIG_CAN)
FORCE_EXPORT_SYM(can_add_rx_filter);
#endif

#if defined(CONFIG_DYNAMIC_INTERRUPTS)
EXPORT_SYMBOL(arch_irq_connect_dynamic);
EXPORT_SYMBOL(arch_irq_disconnect_dynamic);
EXPORT_SYMBOL(k_is_in_isr);
EXPORT_SYMBOL(k_is_preempt_thread);
EXPORT_SYMBOL(arm_irq_enable);
EXPORT_SYMBOL(arm_irq_disable);
EXPORT_SYMBOL(arm_irq_is_enabled);
EXPORT_SYMBOL(arm_irq_priority_set);
#endif

#if defined(__arm__)
EXPORT_SYMBOL(SystemCoreClock);
#endif

#if defined(CONFIG_DEVICE_DEPS)
EXPORT_SYMBOL(device_from_handle);
/* symbols required by device_from_handle */
STRUCT_SECTION_START_EXTERN(device);
STRUCT_SECTION_END_EXTERN(device);
EXPORT_SYMBOL(TYPE_SECTION_START(device));
EXPORT_SYMBOL(TYPE_SECTION_END(device));
#endif

#if defined(CONFIG_BOARD_ARDUINO_NANO_CONNECT)
extern uint32_t magic_location[3];
EXPORT_SYMBOL(magic_location);
#endif

#if defined(CONFIG_REGULATOR)
FORCE_EXPORT_SYM(regulator_enable);
FORCE_EXPORT_SYM(regulator_disable);
#endif

#if defined(CONFIG_LORAWAN)
FORCE_EXPORT_SYM(lorawan_start);
FORCE_EXPORT_SYM(lorawan_join);
FORCE_EXPORT_SYM(lorawan_send);
FORCE_EXPORT_SYM(lorawan_set_region);
FORCE_EXPORT_SYM(lorawan_set_class);
FORCE_EXPORT_SYM(lorawan_set_datarate);
FORCE_EXPORT_SYM(lorawan_set_channels_mask);
FORCE_EXPORT_SYM(lorawan_set_conf_msg_tries);
FORCE_EXPORT_SYM(lorawan_enable_adr);
FORCE_EXPORT_SYM(lorawan_get_min_datarate);
FORCE_EXPORT_SYM(lorawan_get_payload_sizes);
FORCE_EXPORT_SYM(lorawan_request_link_check);
FORCE_EXPORT_SYM(lorawan_request_device_time);
FORCE_EXPORT_SYM(lorawan_device_time_get);
FORCE_EXPORT_SYM(lorawan_register_battery_level_callback);
FORCE_EXPORT_SYM(lorawan_register_downlink_callback);
FORCE_EXPORT_SYM(lorawan_register_dr_changed_callback);
FORCE_EXPORT_SYM(lorawan_register_link_check_ans_callback);
#endif

#if defined(CONFIG_REBOOT)
FORCE_EXPORT_SYM(sys_reboot);
#endif

EXPORT_SYMBOL(sketch_header_v1_verify);

#ifdef CONFIG_BOARD_ARDUINO_OPTA
#include <board.h>
EXPORT_SYMBOL(opta_get_board_info);
#endif

#if defined(CONFIG_SETTINGS)
#include <zephyr/settings/settings.h>

EXPORT_SYMBOL(settings_subsys_init);
EXPORT_SYMBOL(settings_delete);
EXPORT_SYMBOL(settings_save_one);
EXPORT_SYMBOL(settings_load_one);
EXPORT_SYMBOL(settings_get_val_len);
EXPORT_SYMBOL(settings_storage_get);
EXPORT_SYMBOL(settings_load_subtree_direct);
#endif

#if defined(CONFIG_NVS)
#include <zephyr/kvss/nvs.h>

EXPORT_SYMBOL(nvs_clear);
EXPORT_SYMBOL(nvs_mount);
#endif

#ifdef CONFIG_CRC32_IEEE
#include <zephyr/sys/crc.h>
EXPORT_SYMBOL(crc32_ieee_update);
#endif

#if defined(CONFIG_RETENTION_BOOT_MODE)
EXPORT_SYMBOL(bootmode_set);
#endif
