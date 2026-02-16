set -e
set -u

RD_DIR=/home/eugene/git/rd
mkdir -p logs

# Configure trace source to use all CPU INST sources
export MTI_TRACE_CONFIG=trace_sources_config-all_cpus.json

# Clean up previous trace file
rm -f perfetto_trace.pftrace

echo "=== Starting Fast Models Simulation ==="
echo "Trace config: $MTI_TRACE_CONFIG"
echo "Simulation log: logs/simulation.log"
echo ""

# removed iris server and run-now options:
# -I \
# -R \

/home/eugene/FVP_RD_V3_R1/models/Linux64_armv8l_GCC-9.3/FVP_RD_V3_R1 \
-C socket0.css0.sysctrl.rse.rom.raw_image=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_rom.bin \
--data socket0.css0.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_flash.bin@0xB0000000 \
--data socket0.css0.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_vm0_0.bin@0x31000400 \
--data socket0.css0.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_vm1_0.bin@0x31080000 \
-C socket0.css1.sysctrl.rse.rom.raw_image=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_rom.bin \
--data socket0.css1.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_flash.bin@0xB0000000 \
--data socket0.css1.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_vm0_1.bin@0x31000400 \
--data socket0.css1.sysctrl.rse.cpu=$RD_DIR/output/rdv3r1/rdv3r1/tf_m_vm1_1.bin@0x31080000 \
-C socket0.ros0.flashloader0.fname=$RD_DIR/output/rdv3r1/rdv3r1/fip-uefi.bin \
-C socket0.ros0.flashloader1.fname=$RD_DIR/model-scripts/rdinfra/platforms/rdv3r1/nor1_flash.img \
-C socket0.ros0.flashloader1.fnameWrite=$RD_DIR/model-scripts/rdinfra/platforms/rdv3r1/nor1_flash.img \
-C socket0.ros0.flashloader2.fname=$RD_DIR/model-scripts/rdinfra/platforms/rdv3r1/nor2_flash.img \
-C socket0.ros0.flashloader2.fnameWrite=$RD_DIR/model-scripts/rdinfra/platforms/rdv3r1/nor2_flash.img \
-C socket0.css0.sysctrl.rse.DISABLE_GATING=true \
-C socket0.css1.sysctrl.rse.DISABLE_GATING=true \
-C socket0.ros0.dram_2nd_range_base=0x20080000000 \
-C socket0.ros0.dram_2nd_range_top=0x201FFFFFFFF \
-C socket0.ros1.dram_2nd_range_base=0x30080000000 \
-C socket0.ros1.dram_2nd_range_top=0x301FFFFFFFF \
-C socket0.css0.gic_distributor.SPI-blocks=60 \
-C socket0.css1.gic_distributor.SPI-blocks=60 \
-C socket0.css0.gic_distributor.enable-local-cross-chip-addressing=false \
-C socket0.css1.gic_distributor.enable-local-cross-chip-addressing=false \
-C socket0.css0.sysctrl.rse.CMU4_NUM_DB_CH=5 \
-C socket0.css1.sysctrl.rse.CMU4_NUM_DB_CH=5 \
-C socket0.board0.rse2rse_mhu0.NUM_CH=16 \
-C socket0.board1.rse2rse_mhu0.NUM_CH=16 \
-C socket0.css0.sysctrl.rse.CMU0_NUM_DB_CH=16 \
-C socket0.css1.sysctrl.rse.CMU0_NUM_DB_CH=16 \
-C socket0.ros0.virtioblockdevice.image_path=$RD_DIR/output/rdv3r1/grub-busybox.img \
-C socket0.ros0.pl031_rtc0.RTCDR_use_current_time=0 \
-C socket0.ros0.pl031_rtc1.RTCDR_use_current_time=0 \
-C socket0.ros0.smsc_91c111.mac_address=00:02:f7:ef:00:00 \
-C socket0.ros0.virtio_net.mac_address=00:02:f7:ef:00:00 \
-C socket0.ros0.virtio_rng.seed=1 \
-C socket0.css0.sysctrl.rse.cryptocell.RNG_SEED=1 \
-C socket0.ros1.pl031_rtc0.RTCDR_use_current_time=0 \
-C socket0.ros1.pl031_rtc1.RTCDR_use_current_time=0 \
-C socket0.ros1.smsc_91c111.mac_address=00:02:f7:ef:00:00 \
-C socket0.ros1.virtio_net.mac_address=00:02:f7:ef:00:00 \
-C socket0.ros1.virtio_rng.seed=1 \
-C socket0.css1.sysctrl.rse.cryptocell.RNG_SEED=1 \
-C socket0.pcie_group0_to_css0.pcie4.hierarchy_file_name="<default>" \
-C socket0.pcie_group0_to_css0.pcie4.pcie_rc.ahci0.endpoint.ats_supported=true \
-C socket0.pcie_group1_to_css0.pcie4.hierarchy_file_name="<default>" \
-C socket0.pcie_group1_to_css0.pcie4.pcie_rc.ahci0.endpoint.ats_supported=true \
-C socket0.pcie_group0_to_css1.pcie4.hierarchy_file_name="<default>" \
-C socket0.pcie_group0_to_css1.pcie4.pcie_rc.ahci0.endpoint.ats_supported=true \
-C socket0.pcie_group1_to_css1.pcie4.hierarchy_file_name="<default>" \
-C socket0.pcie_group1_to_css1.pcie4.pcie_rc.ahci0.endpoint.ats_supported=true \
-C socket0.pcie_group0_to_css0.pcie0.cfg_start=0x10000000000 \
-C socket0.pcie_group0_to_css0.pcie1.cfg_start=0x10000000000 \
-C socket0.pcie_group0_to_css0.pcie2.cfg_start=0x10000000000 \
-C socket0.pcie_group0_to_css0.pcie3.cfg_start=0x10000000000 \
-C socket0.pcie_group0_to_css0.pcie4.cfg_start=0x10000000000 \
-C socket0.pcie_group0_to_css0.pcie0.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group0_to_css0.pcie1.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group0_to_css0.pcie2.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group0_to_css0.pcie3.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group0_to_css0.pcie4.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group1_to_css0.pcie0.cfg_start=0x10000000000 \
-C socket0.pcie_group1_to_css0.pcie1.cfg_start=0x10000000000 \
-C socket0.pcie_group1_to_css0.pcie2.cfg_start=0x10000000000 \
-C socket0.pcie_group1_to_css0.pcie3.cfg_start=0x10000000000 \
-C socket0.pcie_group1_to_css0.pcie4.cfg_start=0x10000000000 \
-C socket0.pcie_group1_to_css0.pcie0.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group1_to_css0.pcie1.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group1_to_css0.pcie2.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group1_to_css0.pcie3.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group1_to_css0.pcie4.cfg_end=0x1000FFFFFFF \
-C socket0.pcie_group0_to_css0.pcie0.mem1_start=0x10100000000 \
-C socket0.pcie_group0_to_css0.pcie1.mem1_start=0x10100000000 \
-C socket0.pcie_group0_to_css0.pcie2.mem1_start=0x10100000000 \
-C socket0.pcie_group0_to_css0.pcie3.mem1_start=0x10100000000 \
-C socket0.pcie_group0_to_css0.pcie4.mem1_start=0x10100000000 \
-C socket0.pcie_group0_to_css0.pcie0.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group0_to_css0.pcie1.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group0_to_css0.pcie2.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group0_to_css0.pcie3.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group0_to_css0.pcie4.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group1_to_css0.pcie0.mem1_start=0x10100000000 \
-C socket0.pcie_group1_to_css0.pcie1.mem1_start=0x10100000000 \
-C socket0.pcie_group1_to_css0.pcie2.mem1_start=0x10100000000 \
-C socket0.pcie_group1_to_css0.pcie3.mem1_start=0x10100000000 \
-C socket0.pcie_group1_to_css0.pcie4.mem1_start=0x10100000000 \
-C socket0.pcie_group1_to_css0.pcie0.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group1_to_css0.pcie1.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group1_to_css0.pcie2.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group1_to_css0.pcie3.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group1_to_css0.pcie4.mem1_end=0x110FFFFFFFF \
-C socket0.pcie_group0_to_css1.pcie0.cfg_start=0x10010000000 \
-C socket0.pcie_group0_to_css1.pcie1.cfg_start=0x10010000000 \
-C socket0.pcie_group0_to_css1.pcie2.cfg_start=0x10010000000 \
-C socket0.pcie_group0_to_css1.pcie3.cfg_start=0x10010000000 \
-C socket0.pcie_group0_to_css1.pcie4.cfg_start=0x10010000000 \
-C socket0.pcie_group0_to_css1.pcie0.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group0_to_css1.pcie1.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group0_to_css1.pcie2.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group0_to_css1.pcie3.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group0_to_css1.pcie4.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group1_to_css1.pcie0.cfg_start=0x10010000000 \
-C socket0.pcie_group1_to_css1.pcie1.cfg_start=0x10010000000 \
-C socket0.pcie_group1_to_css1.pcie2.cfg_start=0x10010000000 \
-C socket0.pcie_group1_to_css1.pcie3.cfg_start=0x10010000000 \
-C socket0.pcie_group1_to_css1.pcie4.cfg_start=0x10010000000 \
-C socket0.pcie_group1_to_css1.pcie0.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group1_to_css1.pcie1.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group1_to_css1.pcie2.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group1_to_css1.pcie3.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group1_to_css1.pcie4.cfg_end=0x1001FFFFFFF \
-C socket0.pcie_group0_to_css1.pcie0.mem1_start=0x11100000000 \
-C socket0.pcie_group0_to_css1.pcie1.mem1_start=0x11100000000 \
-C socket0.pcie_group0_to_css1.pcie2.mem1_start=0x11100000000 \
-C socket0.pcie_group0_to_css1.pcie3.mem1_start=0x11100000000 \
-C socket0.pcie_group0_to_css1.pcie4.mem1_start=0x11100000000 \
-C socket0.pcie_group0_to_css1.pcie0.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group0_to_css1.pcie1.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group0_to_css1.pcie2.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group0_to_css1.pcie3.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group0_to_css1.pcie4.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group1_to_css1.pcie0.mem1_start=0x11100000000 \
-C socket0.pcie_group1_to_css1.pcie1.mem1_start=0x11100000000 \
-C socket0.pcie_group1_to_css1.pcie2.mem1_start=0x11100000000 \
-C socket0.pcie_group1_to_css1.pcie3.mem1_start=0x11100000000 \
-C socket0.pcie_group1_to_css1.pcie4.mem1_start=0x11100000000 \
-C socket0.pcie_group1_to_css1.pcie0.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group1_to_css1.pcie1.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group1_to_css1.pcie2.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group1_to_css1.pcie3.mem1_end=0x120FFFFFFFF \
-C socket0.pcie_group1_to_css1.pcie4.mem1_end=0x120FFFFFFFF \
-C socket0.css0.sysctrl.rse_uart.out_file=logs/refinfra-686664-uart-rse_2025-12-25_18.17.25.txt \
-C socket0.css0.sysctrl.rse_uart.unbuffered_output=1 \
-C socket0.css0.sysctrl.rse_uart.uart_enable=true \
-C socket0.css1.sysctrl.rse_uart.out_file=logs/refinfra-686664-uart-rse_2025-12-25_18.17.25_1.txt \
-C socket0.css1.sysctrl.rse_uart.unbuffered_output=1 \
-C socket0.css1.sysctrl.rse_uart.uart_enable=true \
-C socket0.css0.sysctrl.scp.pl011_uart_scp.out_file=logs/refinfra-686664-uart-0-scp_2025-12-25_18.17.25.txt \
-C socket0.css0.sysctrl.scp.pl011_uart_scp.unbuffered_output=1 \
-C socket0.css0.sysctrl.scp.pl011_uart_scp.uart_enable=true \
-C socket0.css1.sysctrl.scp.pl011_uart_scp.out_file=logs/refinfra-686664-uart-0-scp_2025-12-25_18.17.25_1.txt \
-C socket0.css1.sysctrl.scp.pl011_uart_scp.unbuffered_output=1 \
-C socket0.css1.sysctrl.scp.pl011_uart_scp.uart_enable=true \
-C socket0.css0.sysctrl.scp.pl011_uart_lcp.out_file=logs/refinfra-686664-uart-lcp_2025-12-25_18.17.25.txt \
-C socket0.css0.sysctrl.scp.pl011_uart_lcp.unbuffered_output=1 \
-C socket0.css0.sysctrl.scp.pl011_uart_lcp.uart_enable=true \
-C socket0.css1.sysctrl.scp.pl011_uart_lcp.out_file=logs/refinfra-686664-uart-lcp_2025-12-25_18.17.25_1.txt \
-C socket0.css1.sysctrl.scp.pl011_uart_lcp.unbuffered_output=1 \
-C socket0.css1.sysctrl.scp.pl011_uart_lcp.uart_enable=true \
-C socket0.css0.sysctrl.mcp.pl011_uart_mcp.out_file=logs/refinfra-686664-uart-0-mcp_2025-12-25_18.17.25.txt \
-C socket0.css0.sysctrl.mcp.pl011_uart_mcp.unbuffered_output=1 \
-C socket0.css0.sysctrl.mcp.pl011_uart_mcp.uart_enable=true \
-C socket0.css1.sysctrl.mcp.pl011_uart_mcp.out_file=logs/refinfra-686664-uart-0-mcp_2025-12-25_18.17.25_1.txt \
-C socket0.css1.sysctrl.mcp.pl011_uart_mcp.unbuffered_output=1 \
-C socket0.css1.sysctrl.mcp.pl011_uart_mcp.uart_enable=true \
-C socket0.css0.ap_periph.sec_uart.out_file=logs/refinfra-686664-uart-0-sec_2025-12-25_18.17.25.txt \
-C socket0.css0.ap_periph.sec_uart.unbuffered_output=1 \
-C socket0.css0.ap_periph.sec_uart.uart_enable=true \
-C socket0.css0.ap_periph.ns_uart1.out_file=logs/refinfra-686664-ap_rmm_ns_2025-12-25_18.17.25.txt \
-C socket0.css0.ap_periph.ns_uart1.unbuffered_output=1 \
-C socket0.css0.ap_periph.ns_uart1.uart_enable=true \
-C socket0.css0.ap_periph.ns_uart0.out_file=logs/refinfra-686664-uart-0-nsec_2025-12-25_18.17.25.txt \
-C socket0.css0.ap_periph.ns_uart0.unbuffered_output=1 \
-C socket0.css0.ap_periph.ns_uart0.uart_enable=true \
--simlimit 0.1 \
--plugin ./perfetto_trace.so \
--stat 2>&1 | tee logs/simulation.log

# Check if trace file was generated
echo ""
echo "=== Simulation Complete ==="
if [ -f perfetto_trace.pftrace ]; then
    echo "✓ Trace file generated: $(ls -lh perfetto_trace.pftrace | awk '{print $9, $5}')"
else
    echo "⚠ Warning: Trace file not found"
fi
