/**
 * @file modbus_server.h
 * @brief Modbus TCP server (slave) exposing the process image.
 *
 * Register map (unit id 1, port CONFIG_NODE_MODBUS_PORT):
 *
 * Input registers (FC04, read-only)
 *   IR0   pressure            bar x 100
 *   IR1   loop current        mA x 100
 *   IR2   tank level          % x 10
 *   IR3   light               % x 10
 *   IR4   temperature         degC x 10 (signed)
 *   IR5   humidity            %RH x 10
 *   IR6   fault flags         bit0 loop fault, bit1 DHT11, bit2 acquisition stalled
 *   IR7   alarms active       bit0 pressure high, bit1 level low, bit2 temp high, bit3 sensor fault
 *   IR8   alarms unacknowledged (same bits)
 *   IR9   uptime (s)          high word
 *   IR10  uptime (s)          low word
 *   IR11  samples processed   low word
 *   IR12  queue overruns      low word
 *   IR13  heartbeat           +1 at each refresh: lets the SCADA detect frozen data
 *
 * Holding registers (FC03 / FC06 / FC16)
 *   HR0   command             write 1 = acknowledge all alarms (reset to 0 once executed)
 */
#pragma once

/** Starts the server task. It waits for Wi-Fi, then serves requests forever. */
void modbus_server_start(void);
