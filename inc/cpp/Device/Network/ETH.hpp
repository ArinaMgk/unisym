// ASCII CPP-ISO11 TAB4 LF
// Docutitle: [Device] Ethernet
// Codifiers: @ArinaMgk
// Attribute: Arn-Covenant Any-Architect Env-Freestanding Non-Dependence
// Copyright: UNISYM, under Apache License 2.0

#ifndef _INC_DEVICE_NETWORK_ETH
#define _INC_DEVICE_NETWORK_ETH
#include "../../../c/stdinc.h"
#if defined(_MCU_STM32H7x)
#include "../../../c/driver/_predefine/predef.eth.hpp"
#include "../../reference"
#include "../../interrupt"
#include "../../atomic"
#include "../../System/Network/Layer/Link.hpp"
#include "../../../c/system/uoption.h"
#include "../AFIO"
extern "C" void ETH_IRQHandler();
extern "C" void ETH_WKUP_IRQHandler();
namespace uni {
	enum class ETHState : byte { Reset=0x00, Ready=0x10, Busy=0x23, BusyTransmit=0x21, BusyReceive=0x22, Error=0xE0 };
	struct ETHDescriptor {
		volatile uint32 DESC0;
		volatile uint32 DESC1;
		volatile uint32 DESC2;
		volatile uint32 DESC3;
		uint32 backup_addr0;
		uint32 backup_addr1;
	};
	struct ETHBuffer {
		uint8 *buffer;
		uint32 len;
		ETHBuffer *next;
	};
	struct ETHTransmitDescriptorList {
		uint32  tx_desc[_ETH_TX_DESC_CNT];
		uint32  cur_tx_desc;
	};
	struct ETHReceiveDescriptorList {
		uint32 rx_desc[_ETH_RX_DESC_CNT];
		uint32 cur_rx_desc;
		uint32 first_app_desc;
		uint32 app_desc_nbr;
		uint32 app_context_desc;
		uint32 it_mode;
	};
	struct ETHTransmitConfig_t {
		uint32 attributes;
		uint32 length;
		ETHBuffer *tx_buffer;
		uint32 src_addr_ctrl;
		uint32 crc_pad_ctrl;
		uint32 checksum_ctrl;
		uint32 max_segment_size;
		uint32 payload_len;
		uint32 tcp_header_len;
		uint32 vlan_tag;
		uint32 vlan_ctrl;
		uint32 inner_vlan_tag;
		uint32 inner_vlan_ctrl;
	};
	struct ETHReceiveInfo {
		uint32 segment_cnt;
		uint32 vlan_tag;
		uint32 inner_vlan_tag;
		uint32 checksum;
		uint32 header_type;
		uint32 payload_type;
		uint32 mac_filter_status;
		uint32 l3_filter_status;
		uint32 l4_filter_status;
		uint32 error_code;
	};
	struct ETHMACConfig_t {
		uint32         source_addr_control;
		bool  checksum_offload;
		uint32         inter_packet_gap_val;
		bool  giant_packet_size_limit_control;
		bool  support2_k_packet;
		bool  crc_strip_type_packet;
		bool  automatic_pad_crc_strip;
		bool  watchdog;
		bool  jabber;
		bool  jumbo_packet;
		uint32         speed;
		uint32         duplex_mode;
		bool  loopback_mode;
		bool  carrier_sense_before_transmit;
		bool  receive_own;
		bool  carrier_sense_during_transmit;
		bool  retry_transmission;
		uint32         back_off_limit;
		bool  deferral_check;
		uint32         preamble_length;
		bool  unicast_slow_protocol_packet_detect;
		bool  slow_protocol_detect;
		bool  crc_checking_rx_packets;
		uint32         giant_packet_size_limit;
		bool  extended_inter_packet_gap;
		uint32         extended_inter_packet_gap_val;
		bool  programmable_watchdog;
		uint32         watchdog_timeout;
		uint32        pause_time;
		bool  zero_quanta_pause;
		uint32         pause_low_threshold;
		bool  transmit_flow_control;
		bool  unicast_pause_packet_detect;
		bool  receive_flow_control;
		uint32         transmit_queue_mode;
		uint32         receive_queue_mode;
		bool  drop_tcpip_checksum_error_packet;
		bool  forward_rx_error_packet;
		bool  forward_rx_undersized_good_packet;
	};
	struct ETHDMAConfig_t {
		uint32        dma_arbitration;
		bool address_aligned_beats;
		uint32        burst_mode;
		bool rebuild_inc_rx_burst;
		bool pb_lx8_mode;
		uint32        tx_dma_burst_length;
		bool second_packet_operate;
		uint32        rx_dma_burst_length;
		bool flush_rx_packet;
		bool tcp_segmentation;
		uint32        maximum_segment_size;
	};
	struct ETHConfig_t {
		uint8                     *mac_addr;
		ETHInterface   media_interface;
		ETHDescriptor          *tx_desc;
		ETHDescriptor          *rx_desc;
		uint32                    rx_buff_len;
	};
	struct ETHMACFilterConfig_t {
		bool promiscuous_mode;
		bool receive_all_mode;
		bool hach_or_perfect_filter;
		bool hash_unicast;
		bool hash_multicast;
		bool pass_all_multicast;
		bool src_addr_filtering;
		bool src_addr_inverse_filtering;
		bool dest_addr_inverse_filtering;
		bool broadcast_filter;
		uint32        control_packets_filter;
	};
	struct ETHPowerDownConfig_t {
		bool wake_up_packet;
		bool magic_packet;
		bool global_unicast;
		bool wake_up_forward;
	};
	struct ETHReceiveVLANConfig_t {
		bool inner_vlan_tag_in_status;
		uint32 strip_inner_vlan_tag;
		bool inner_vlan_tag;
		bool double_vlan_processing;
		bool vlan_tag_hash_table_match;
		bool vlan_tag_in_status;
		uint32 strip_vlan_tag;
		uint32 vlan_type_check;
		bool vlan_tag_inverce_match;
	};
	struct ETHTransmitVLANConfig_t {
		bool source_tx_desc;
		bool svlan_type;
		uint32 vlan_tag_control;
	};
	struct ETHL3FilterConfig_t {
		uint32 protocol;
		uint32 src_addr_filter_match;
		uint32 dest_addr_filter_match;
		uint32 src_addr_higher_bits_match;
		uint32 dest_addr_higher_bits_match;
		uint32 ip4_src_addr;
		uint32 ip4_dest_addr;
		uint32 ip6_addr[4];
	};
	struct ETHL4FilterConfig_t {
		uint32 protocol;
		uint32 src_port_filter_match;
		uint32 dest_port_filter_match;
		uint32 source_port;
		uint32 destination_port;
	};
	static_assert(sizeof(ETHDescriptor) == 24, "ETH descriptor stride must match the 8-byte skip");
	/* DMA descriptors and frame buffers must be reachable, Normal non-cacheable memory.
	Pin multiplexing and the external PHY reset belong to board code. */
	class ETH_t : public RuptTrait, public Network::LinkDevice {
	public:
		Handler_t handler_transmit = nullptr, handler_receive = nullptr;
		Handler_t handler_dma_error = nullptr, handler_mac_error = nullptr;
		Handler_t handler_power_management = nullptr, handler_low_power_idle = nullptr, handler_wakeup = nullptr;
		const char* getName() const override { return "ETH1"; }
		Network::LinkMedium getMedium() const override { return Network::LinkMedium::Ethernet; }
		Network::LinkState getLinkState() const override;
		/* Board/OS code reports the PHY result after configuring MAC speed and duplex.
		   Ignored before initialization. This does not access or configure the PHY. */
		void setLinkState(Network::LinkState value);
		Network::MacAddress getAddress() const override;
		stduint getMtu() const override { return 1500; }
		Request_t getRequest() const;
		bool isAble() const;
		// Foreground, serialized with low-level TX. Input memory can be reused on every return path.
		stdsint Send(const Network::LinkFrameView& frame) override;
		// Too-small buffers retain the pending frame and report the required length for retry.
		stdsint Receive(Network::LinkMutableFrameView& frame) override;
		stdsint Control(stduint command, void* args) override;
		void getStatistics(Network::LinkStatistics& statistics) const override;
		bool setMode(const ETHConfig_t& config);
		bool canMode();
		bool setReceiveBuffer(uint32 index, uint8 *buffer1, uint8 *buffer2 = nullptr);
		uint8 getReceiveReady();
		bool getReceiveBuffer(ETHBuffer *buffers);
		bool getReceiveLength(uint32 *length);
		bool getReceiveInfo(ETHReceiveInfo *info);
		bool RebuildReceiveDescriptors();
		bool ReadPHYRegister(uint32 phy_address, uint32 phy_register, uint32 *value);
		bool WritePHYRegister(uint32 phy_address, uint32 phy_register, uint32 value);
		bool getMACConfig(ETHMACConfig_t *macconf);
		bool getDMAConfig(ETHDMAConfig_t *dmaconf);
		bool setMACConfig(ETHMACConfig_t *macconf);
		bool setDMAConfig(ETHDMAConfig_t *dmaconf);
		void setMDIOClockRange();
		bool setMACFilterConfig(ETHMACFilterConfig_t *filter);
		bool getMACFilterConfig(ETHMACFilterConfig_t *filter);
		bool setSourceMACAddressMatch(uint32 address_offset, uint8 *mac_address);
		bool setHashTable(uint32 *hash_table);
		void setReceiveVLANIdentifier(uint32 comparison_bits, uint32 vlan_identifier);
		bool setWakeUpFilter(uint32 *filter, uint32 count);
		ETHState getState();
		uint32 getError();
		uint32 getDMAError();
		uint32 getMACError();
		uint32 getMACWakeUpSource();
		void setARPAddressMatch(uint32 ip_address);
		bool setL4FilterConfig(uint32 filter_index , ETHL4FilterConfig_t *filter);
		bool getL4FilterConfig(uint32 filter_index, ETHL4FilterConfig_t *filter);
		bool setL3FilterConfig(uint32 filter_index, ETHL3FilterConfig_t *filter);
		bool getL3FilterConfig(uint32 filter_index, ETHL3FilterConfig_t *filter);
		bool getReceiveVLANConfig(ETHReceiveVLANConfig_t *vlan_config);
		bool setReceiveVLANConfig(ETHReceiveVLANConfig_t *vlan_config);
		void setVLANHashTable(uint32 hash_table);
		bool getTransmitVLANConfig(uint32 vlan_tag ,ETHTransmitVLANConfig_t *vlan_config);
		bool setTransmitVLANConfig(uint32 vlan_tag ,ETHTransmitVLANConfig_t *vlan_config);
		void setTransmitVLANIdentifier(uint32 vlan_tag ,uint32 vlan_identifier);
		uint32 getMACLowPowerIdleEvent();
		bool Start(IOMethod method = IOMethod::Loop);
		/* The packet configuration and all referenced buffers must remain valid until DMA completion.
		   A timeout does not release a descriptor still owned by DMA. */
		bool Transmit(ETHTransmitConfig_t* packet, IOMethod method = IOMethod::Loop, uint32 timeout_ms = 1000);
		bool Stop();
		void enARPOffload(bool ena = true);
		void enL3L4Filtering(bool ena = true);
		void enVLANProcessing(bool ena = true);
		void enLowPowerIdle(bool ena = true, bool automatic_transmit = false, bool stop_transmit_clock = false);
		void enPowerDown(bool ena, ETHPowerDownConfig_t* config = nullptr);
		void enClock(bool ena = true);
		Reference_T<uint32> operator[](ETHReg reg) const { return Reference_T<uint32>(_ETH_BASE + uint32(reg) * 4U); }
		_COM_DEF_Interrupt_Interface();
	private:
		static ETH_t* volatile active_device;
		ETHConfig_t configuration{};
		ETHTransmitDescriptorList transmit_descriptors{};
		ETHReceiveDescriptorList receive_descriptors{};
		volatile ETHState state = ETHState::Reset, receive_state = ETHState::Reset;
		volatile uint32 error_code = 0, dma_error_code = 0, mac_error_code = 0;
		volatile uint32 mac_wakeup_event = 0, mac_low_power_idle_event = 0;
		Network::LinkStatistics link_statistics{};
		Network::LinkState link_state = Network::LinkState::Down;
		Atomic<bool> link_operation{false};
		alignas(32) uint8 link_transmit_buffer[1536]{};
		void IRQHandler();
		void ConfigureMAC(ETHMACConfig_t *macconf);
		void ConfigureDMA(ETHDMAConfig_t *dmaconf);
		void ConfigureMACDMA();
		void ConfigureMDIOClock();
		void InitializeTransmitDescriptors();
		void InitializeReceiveDescriptors();
		uint32 PrepareTransmitDescriptors(ETHTransmitConfig_t *packet, uint32 it_mode);
		friend void ::ETH_IRQHandler();
		friend void ::ETH_WKUP_IRQHandler();
	};
	extern ETH_t ETH1;
}
#endif
#endif
