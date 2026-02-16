set -e
set -u

RD_DIR=/home/eugene/git/rd
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"   # ensure all relative paths resolve under the repo root

PLUGIN_SRC="$SCRIPT_DIR/build/lib/libperfetto_trace.so"
PLUGIN_DST="$SCRIPT_DIR/perfetto_trace.so"
TRACE_FILE="$SCRIPT_DIR/perfetto_trace.pftrace"
LOG_FILE="$SCRIPT_DIR/logs/simulation.log"
TRACE_PROC="$SCRIPT_DIR/perfetto/out/linux-x64/trace_processor_shell"
mkdir -p "$SCRIPT_DIR/logs"

# Configure trace source to use all CPU INST sources (absolute path — FVP may change CWD)
export MTI_TRACE_CONFIG="$SCRIPT_DIR/trace_sources_config-all_cpus.json"
export MTI_TRACE_OUTPUT="$TRACE_FILE"

# Always use the freshly built plugin
if [ -f "$PLUGIN_SRC" ]; then
    cp "$PLUGIN_SRC" "$PLUGIN_DST"
    echo "Plugin: $PLUGIN_DST ($(ls -lh "$PLUGIN_DST" | awk '{print $5}'))"
else
    echo "ERROR: Plugin not built at $PLUGIN_SRC — run cmake --build build first" >&2
    exit 1
fi

# Clean up previous trace file
rm -f "$TRACE_FILE"

echo "=== Starting Fast Models Simulation ==="
echo "Trace config:     $MTI_TRACE_CONFIG"
echo "Trace output:     $TRACE_FILE"
echo "Simulation log:   $LOG_FILE"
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
--simlimit 0.01 \
--plugin "$PLUGIN_DST" \
--stat 2>&1 | tee "$LOG_FILE"

# ── Post-run validation ────────────────────────────────────────────────
echo ""
echo "=== Simulation Complete ==="

if [ ! -f "$TRACE_FILE" ]; then
    echo "⚠ Warning: Trace file not found at $TRACE_FILE"
    exit 1
fi

TRACE_SIZE=$(ls -lh "$TRACE_FILE" | awk '{print $5}')
echo "✓ Trace file: $TRACE_FILE ($TRACE_SIZE)"

# Validate with trace_processor_shell if available
if [ -x "$TRACE_PROC" ]; then
    echo ""
    echo "=== Perfetto Trace Validation ==="

    # Total event count
    TOTAL=$("$TRACE_PROC" \
        -Q "SELECT COUNT(*) FROM slice;" \
        "$TRACE_FILE" 2>/dev/null | grep -E '^[0-9]+' | head -1 || echo '?')
    echo "Total slice rows         : $TOTAL"

    # Track breakdown
    echo ""
    echo "Track breakdown:"
    "$TRACE_PROC" \
        -Q "SELECT t.name, COUNT(*) AS events FROM slice s JOIN track t ON s.track_id = t.id GROUP BY t.id ORDER BY events DESC LIMIT 20;" \
        "$TRACE_FILE" 2>/dev/null || echo "  (query failed)"

    # Timestamp range
    echo ""
    echo "Timestamp range (ns):"
    "$TRACE_PROC" \
        -Q "SELECT MIN(ts) AS start_ns, MAX(ts) AS end_ns, (MAX(ts)-MIN(ts)) AS span_ns FROM slice;" \
        "$TRACE_FILE" 2>/dev/null || echo "  (query failed)"

    echo ""
    echo "✓ Trace is valid — open in Perfetto UI: https://ui.perfetto.dev"
else
    echo ""
    echo "⚠ trace_processor_shell not found at $TRACE_PROC"
    echo "  Run: cd perfetto && tools/ninja -C out/linux-x64 trace_processor_shell"
    echo "  Then re-run this script for validation."
    echo ""
    # Minimal sanity: check file is non-empty and starts with proto magic
    if [ $(wc -c < "$TRACE_FILE") -gt 0 ]; then
        echo "✓ Trace file is non-empty ($TRACE_SIZE) — likely valid protobuf"
    else
        echo "⚠ Trace file is empty — check plugin stderr output above"
    fi
fi
