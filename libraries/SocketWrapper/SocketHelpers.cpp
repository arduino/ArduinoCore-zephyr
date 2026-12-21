/*
 * Copyright (c) Arduino s.r.l. and/or its affiliated companies
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "SocketHelpers.h"

#include <zephyr/logging/log.h>
#include <zephyr/net/dns_resolve.h>
LOG_MODULE_DECLARE(sketch, LOG_LEVEL_NONE);

#if defined(CONFIG_DNS_RESOLVER)
// The resolver holds one server: the Kconfig default at boot, then the one
// from each DHCP lease (CONFIG_DNS_RECONFIGURE_CLEANUP lets it replace the
// previous one). A server set with setDnsServerIP() is forced: it is put back
// whenever anything else (a DHCP reply) replaces it. The server it replaced is
// kept, and setDnsServerIP(0.0.0.0) puts that one back.
struct dns_entry {
	uint32_t addr;
	int if_index;
	enum dns_server_source source;
};

static struct k_spinlock dns_lock;
static uint32_t forced_dns_server;           // 0: none
static struct dns_entry replaced_dns_server; // addr 0: none
static struct net_mgmt_event_callback dns_reconf_cb;

static struct dns_entry current_dns_server() {
	struct dns_resolve_context *ctx = dns_resolve_get_default();
	struct dns_entry entry = {};

	if (ctx == nullptr) {
		return entry;
	}

	k_mutex_lock(&ctx->lock, K_FOREVER);
	for (size_t i = 0; i < ARRAY_SIZE(ctx->servers); i++) {
		if (ctx->servers[i].dns_server_addr.ss_family == NET_AF_INET && !ctx->servers[i].is_mdns &&
			!ctx->servers[i].is_llmnr) {
			entry.addr = net_sin(&ctx->servers[i].dns_server)->sin_addr.s_addr;
			entry.if_index = ctx->servers[i].if_index;
			entry.source = ctx->servers[i].source;
			break;
		}
	}
	k_mutex_unlock(&ctx->lock);

	return entry;
}

static int apply_dns_server(const struct dns_entry &entry) {
	struct dns_resolve_context *ctx = dns_resolve_get_default();
	struct net_sockaddr_in sin = {};
	const struct net_sockaddr *servers[] = {(struct net_sockaddr *)&sin, nullptr};
	// Always pass the interface: a slot keeps the one of the server it
	// replaces otherwise
	int interfaces[] = {entry.if_index, 0};

	// The resolver matches servers by address only, and keeps one that is
	// already there with its interface and source (e.g. the DHCP server being
	// forced). Should a lost lease remove it, NET_EVENT_DNS_SERVER_DEL puts it
	// back.
	if (current_dns_server().addr == entry.addr) {
		return 0;
	}

	sin.sin_family = NET_AF_INET;
	sin.sin_addr.s_addr = entry.addr;

	int ret =
		dns_resolve_reconfigure_with_interfaces(ctx, nullptr, servers, interfaces, entry.source);
	if (ret < 0) {
		return ret;
	}

	// Without CONFIG_DNS_RECONFIGURE_CLEANUP the server is only added to
	// a free slot, and the resolver reports no error when there is none
	return (current_dns_server().addr == entry.addr) ? 0 : -ENOSPC;
}

static uint32_t get_forced_dns_server() {
	k_spinlock_key_t key = k_spin_lock(&dns_lock);
	uint32_t server = forced_dns_server;
	k_spin_unlock(&dns_lock, key);
	return server;
}

static void dns_reconf_handler(struct net_mgmt_event_callback *cb, uint64_t mgmt_event,
							   struct net_if *iface) {
	ARG_UNUSED(cb);
	ARG_UNUSED(iface);

	if (mgmt_event != NET_EVENT_DNS_SERVERS_RECONFIGURED &&
		mgmt_event != NET_EVENT_DNS_SERVER_DEL) {
		return;
	}

	// A DHCP reply (an OFFER too, not only the lease) may have replaced the
	// forced server, or a lost lease removed it: keep the new one for setDnsServerIP(0.0.0.0), and
	// put the forced one back. Re-read it in case the sketch changed it meanwhile; applying the
	// current server again is a no-op.
	uint32_t server;
	do {
		server = get_forced_dns_server();
		if (server == 0) {
			return;
		}

		// Keep what replaced the forced server, unless it is an earlier forced
		// one (unbound, manual) that this loop is about to replace again
		struct dns_entry cur = current_dns_server();
		bool forced_entry = cur.if_index == 0 && cur.source == DNS_SOURCE_MANUAL;
		if (cur.addr != 0 && cur.addr != server && !forced_entry) {
			k_spinlock_key_t key = k_spin_lock(&dns_lock);
			if (forced_dns_server == server) {
				replaced_dns_server = cur;
			}
			k_spin_unlock(&dns_lock, key);
		}

		apply_dns_server({server, 0, DNS_SOURCE_MANUAL});
	} while (get_forced_dns_server() != server);
}
#endif

int NetworkInterface::dhcp() {
	// If dhcp was never started on this interface, start it, otherwise restart it, so that we force
	// to ask the dhcp server for a new lease
	if (netif->config.dhcpv4.state == NET_DHCPV4_DISABLED) {
		net_dhcpv4_start(netif);
	} else {
		net_dhcpv4_restart(netif);
	}

	LOG_INF("DHCPv4 started...\n");

	return 0;
}

void NetworkInterface::enable_dhcpv4_server(struct net_if *netif, const char *_netmask) {
	static struct in_addr addr;
	static struct in_addr netmaskAddr;

	if (net_addr_pton(AF_INET, String(localIP()).c_str(), &addr)) {
		LOG_ERR("Invalid address: %s", String(localIP()).c_str());
		return;
	}

	if (net_addr_pton(AF_INET, _netmask, &netmaskAddr)) {
		LOG_ERR("Invalid netmask: %s", _netmask);
		return;
	}

	net_if_ipv4_set_gw(netif, &addr);

	if (net_if_ipv4_addr_add(netif, &addr, NET_ADDR_MANUAL, 0) == NULL) {
		LOG_ERR("unable to set IP address for AP interface");
	}

	if (!net_if_ipv4_set_netmask_by_addr(netif, &addr, &netmaskAddr)) {
		LOG_ERR("Unable to set netmask for AP interface: %s", _netmask);
	}

	addr.s4_addr[3] += 10; /* Starting IPv4 address for DHCPv4 address pool. */

	if (net_dhcpv4_server_start(netif, &addr) != 0) {
		LOG_ERR("DHCP server is not started for desired IP");
		return;
	}

	LOG_INF("DHCPv4 server started...\n");
}

void NetworkInterface::MACAddress(uint8_t *mac) {
	if (netif == NULL || netif->if_dev == NULL || mac == NULL) {
		return;
	}
	memcpy(mac, netif->if_dev->link_addr.addr, netif->if_dev->link_addr.len);
}

IPAddress NetworkInterface::localIP() {
	return IPAddress(netif->config.ip.ipv4->unicast[0].ipv4.address.in_addr.s_addr);
}

IPAddress NetworkInterface::subnetMask() {
	return IPAddress(netif->config.ip.ipv4->unicast[0].netmask.s_addr);
}

IPAddress NetworkInterface::gatewayIP() {
	return IPAddress(netif->config.ip.ipv4->gw.s_addr);
}

IPAddress NetworkInterface::dnsServerIP() {
#if defined(CONFIG_DNS_RESOLVER)
	return IPAddress(current_dns_server().addr);
#else
	return arduino::INADDR_NONE;
#endif
}

void NetworkInterface::setMACAddress(const uint8_t *mac) {
	struct ethernet_req_params params = {0};

	if (mac == nullptr) {
		LOG_ERR("MAC address pointer is null");
		return;
	}
	memcpy(&params.mac_address, mac, sizeof(struct net_eth_addr));
	if (!net_eth_is_addr_valid(&params.mac_address)) {
		LOG_ERR("Invalid MAC address");
		return;
	}

	net_if_down(netif); // Ensure the interface is down before changing the MAC address

	int ret = net_mgmt(NET_REQUEST_ETHERNET_SET_MAC_ADDRESS, netif, &params, sizeof(params));
	if (ret != 0) {
		LOG_ERR("Failed to set MAC address via net_mgmt, ret=%d", ret);
	} else {
		LOG_INF("MAC address set successfully via net_mgmt");
	}

	net_if_up(netif); // Bring the interface back up after changing the MAC address
}

int NetworkInterface::begin(bool blocking, uint64_t additional_event_mask) {
	if (!net_if_is_up(netif)) {
		net_if_up(netif);
	}

	dhcp();

	// FIXME: additional_event_mask cannot be ORed here due to how Zephyr
	// events are handled internally. Must be reworked to wait on a sem
	// and register multiple event masks with event_handler instead.
	ARG_UNUSED(additional_event_mask);

	int ret = 0;
	if (blocking && netif->config.dhcpv4.state != NET_DHCPV4_BOUND) {
		ret = net_mgmt_event_wait_on_iface(netif, NET_EVENT_IPV4_DHCP_BOUND, NULL, NULL, NULL,
										   K_SECONDS(10));
	}
	return (ret == 0) ? 1 : 0;
}

void NetworkInterface::end() {
	disconnect();
}

bool NetworkInterface::disconnect() {
	return (net_if_down(netif) == 0);
}

void NetworkInterface::config(const IPAddress ip, const IPAddress dns_server,
							  const IPAddress gateway, const IPAddress subnet) {
	setLocalIP(ip);
	// 0.0.0.0 means no DNS server given: keep the current one
	if (dns_server != arduino::INADDR_NONE) {
		setDnsServerIP(dns_server);
	}
	setGatewayIP(gateway);
	setSubnetMask(subnet);
}

void NetworkInterface::setLocalIP(const IPAddress ip) {
	struct in_addr addr;
	addr.s_addr = ip;

	if (!net_if_ipv4_addr_add(netif, &addr, NET_ADDR_MANUAL, 0)) {
		LOG_ERR("Failed to set local IP address");
		return;
	}
	local_ip = addr;
	LOG_INF("Local IP address set: %s", ip.toString().c_str());
}

void NetworkInterface::setSubnetMask(const IPAddress subnet) {
	struct in_addr netmask_addr;
	netmask_addr.s_addr = subnet;

	// The netmask is bound to an address: use the one set with setLocalIP(),
	// or the current primary one (e.g. assigned by DHCP), as localIP() does
	struct in_addr addr = local_ip;
	if (addr.s_addr == 0 && netif->config.ip.ipv4 != nullptr) {
		addr = netif->config.ip.ipv4->unicast[0].ipv4.address.in_addr;
	}

	if (addr.s_addr == 0 || !net_if_ipv4_set_netmask_by_addr(netif, &addr, &netmask_addr)) {
		LOG_ERR("Failed to set subnet mask: no IPv4 address on the interface");
		return;
	}
	LOG_INF("Subnet mask set: %s", subnet.toString().c_str());
}

void NetworkInterface::setGatewayIP(const IPAddress gateway) {
	struct in_addr gw_addr;
	gw_addr.s_addr = gateway;
	net_if_ipv4_set_gw(netif, &gw_addr);
	LOG_INF("Gateway IP set: %s", gateway.toString().c_str());
}

void NetworkInterface::setDnsServerIP(const IPAddress dns_server) {
#if defined(CONFIG_DNS_RESOLVER)
	static atomic_t reconf_cb_added;
	uint32_t server = dns_server;
	struct dns_entry entry = {server, 0, DNS_SOURCE_MANUAL};
	k_spinlock_key_t key;

	if (server == 0) {
		// Stop forcing: put back the server the forced one replaced, or the
		// Kconfig default when there was none
		key = k_spin_lock(&dns_lock);
		bool was_forced = forced_dns_server != 0;
		forced_dns_server = 0;
		entry = replaced_dns_server;
		replaced_dns_server = {};
		k_spin_unlock(&dns_lock, key);

		if (!was_forced) {
			return;
		}
#if defined(CONFIG_DNS_SERVER1)
		IPAddress fallback;
		if (entry.addr == 0 && fallback.fromString(CONFIG_DNS_SERVER1)) {
			entry = {(uint32_t)fallback, 0, DNS_SOURCE_UNKNOWN};
		}
#endif
		if (entry.addr == 0) {
			return;
		}
	} else {
		key = k_spin_lock(&dns_lock);
		bool was_forced = forced_dns_server != 0;
		forced_dns_server = server;
		k_spin_unlock(&dns_lock, key);

		if (!was_forced) {
			// Keep the server in use now for setDnsServerIP(0.0.0.0)
			struct dns_entry cur = current_dns_server();
			key = k_spin_lock(&dns_lock);
			replaced_dns_server = cur;
			k_spin_unlock(&dns_lock, key);
		}

		if (atomic_cas(&reconf_cb_added, 0, 1)) {
			net_mgmt_init_event_callback(&dns_reconf_cb, dns_reconf_handler,
										 NET_EVENT_DNS_SERVERS_RECONFIGURED |
											 NET_EVENT_DNS_SERVER_DEL);
			net_mgmt_add_event_callback(&dns_reconf_cb);
		}
	}

	int ret = apply_dns_server(entry);
	if (ret < 0) {
		LOG_ERR("Failed to set DNS server: %d", ret);
		return;
	}
	LOG_INF("DNS server set: %s", IPAddress(entry.addr).toString().c_str());
#else
	ARG_UNUSED(dns_server);
#endif
}
