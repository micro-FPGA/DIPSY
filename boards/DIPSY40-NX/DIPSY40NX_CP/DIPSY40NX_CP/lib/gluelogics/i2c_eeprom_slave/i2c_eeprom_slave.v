// ============================================================================
// i2c_eeprom_slave: I2C target that behaves like a 256-byte EEPROM (24C02).
//
// SPDX-FileCopyrightText: Copyright (c) 2026 MicroFPGA UG (haftungsbeschränkt)
// SPDX-License-Identifier: MIT
//
// Protocol (same as a 24C02):
//   write       : S ADDR+W A word-addr A data A data A ... P
//   read        : S ADDR+R A data A data A ... data N P        (from pointer)
//   random read : S ADDR+W A word-addr A Sr ADDR+R A data ... N P
// The address pointer auto-increments after every byte read or written and
// wraps from 0xFF to 0x00. No write-cycle busy time, no page wrap.
//
// Memory initial contents: byte n = n (0x00, 0x01, ... 0xFF).
//
// Timing: SCL and SDA are synchronised and glitch-filtered in clk_i, which must
// be at least ~20x the SCL frequency (8 MHz is enough for 400 kHz). The
// DIPSY-40NX clkos (18 MHz) or clkop (90 MHz) both work. No clock stretching.
//
// Pins: sda_io is open-drain (drives 0 or Z); SCL and SDA need pull-ups
// (PULLMODE=UP on the FPGA pins is enough for a short loopback).
// ============================================================================

module i2c_eeprom_slave #(
    parameter [6:0] I2C_ADDR = 7'h50
) (
    input  wire clk_i,
    input  wire rst_n_i,
    input  wire scl_i,
    inout  wire sda_io,
    output wire selected_o      // 1 while this device is addressed
);

    localparam [2:0] S_IDLE      = 3'd0,
                     S_RX        = 3'd1,
                     S_ACK_OUT   = 3'd2,
                     S_TX        = 3'd3,
                     S_ACK_IN    = 3'd4,
                     S_WAIT_STOP = 3'd5;

    localparam [1:0] K_ADDR  = 2'd0,
                     K_WADDR = 2'd1,
                     K_WDATA = 2'd2;

    // ------------------------------------------------------------------
    // 256 x 8 memory, synchronous read (fits EBR or distributed RAM)
    // ------------------------------------------------------------------
    reg [7:0] mem [0:255];
    integer i;
    initial begin
        for (i = 0; i < 256; i = i + 1)
            mem[i] = i;     // truncated to 8 bits
    end

    reg        we      = 1'b0;
    reg  [7:0] waddr   = 8'd0;
    reg  [7:0] wdata   = 8'd0;
    reg  [7:0] rd_data = 8'd0;
    reg  [7:0] ptr     = 8'd0;

    always @(posedge clk_i) begin
        if (we)
            mem[waddr] <= wdata;
        rd_data <= mem[ptr];
    end

    // ------------------------------------------------------------------
    // Synchronise and filter SCL/SDA: a new level is taken only after it
    // has been stable for 3 clocks.
    // ------------------------------------------------------------------
    reg [2:0] scl_sync = 3'b111;
    reg [2:0] sda_sync = 3'b111;
    reg       scl_f = 1'b1, sda_f = 1'b1;
    reg       scl_d = 1'b1, sda_d = 1'b1;

    always @(posedge clk_i) begin
        scl_sync <= {scl_sync[1:0], scl_i};
        sda_sync <= {sda_sync[1:0], sda_io};
        if (scl_sync == 3'b111)      scl_f <= 1'b1;
        else if (scl_sync == 3'b000) scl_f <= 1'b0;
        if (sda_sync == 3'b111)      sda_f <= 1'b1;
        else if (sda_sync == 3'b000) sda_f <= 1'b0;
        scl_d <= scl_f;
        sda_d <= sda_f;
    end

    wire scl_rise  =  scl_f & ~scl_d;
    wire scl_fall  = ~scl_f &  scl_d;
    wire start_det =  scl_f &  scl_d &  sda_d & ~sda_f;   // SDA falls, SCL high
    wire stop_det  =  scl_f &  scl_d & ~sda_d &  sda_f;   // SDA rises, SCL high

    // ------------------------------------------------------------------
    // Protocol state machine
    // ------------------------------------------------------------------
    reg [2:0] state   = S_IDLE;
    reg [1:0] rx_kind = K_ADDR;
    reg [3:0] bitcnt  = 4'd0;
    reg [7:0] shreg   = 8'd0;
    reg       rw      = 1'b0;
    reg       ack_in  = 1'b0;
    reg       sda_oe  = 1'b0;

    assign sda_io = sda_oe ? 1'b0 : 1'bz;      // open drain

    assign selected_o = (state == S_ACK_OUT) || (state == S_TX) || (state == S_ACK_IN) ||
                        (state == S_RX && rx_kind != K_ADDR);

    always @(posedge clk_i) begin
        we <= 1'b0;
        if (!rst_n_i) begin
            state  <= S_IDLE;
            sda_oe <= 1'b0;
            bitcnt <= 4'd0;
            ptr    <= 8'd0;
        end else if (start_det) begin            // START or repeated START
            state   <= S_RX;
            rx_kind <= K_ADDR;
            bitcnt  <= 4'd0;
            sda_oe  <= 1'b0;
        end else if (stop_det) begin
            state  <= S_IDLE;
            sda_oe <= 1'b0;
        end else begin
            case (state)
            S_IDLE, S_WAIT_STOP:
                sda_oe <= 1'b0;

            // receive 8 bits (address, word address or data)
            S_RX: begin
                if (scl_rise && bitcnt < 4'd8) begin
                    shreg  <= {shreg[6:0], sda_f};
                    bitcnt <= bitcnt + 4'd1;
                end
                if (scl_fall && bitcnt == 4'd8) begin
                    case (rx_kind)
                    K_ADDR:
                        if (shreg[7:1] == I2C_ADDR) begin
                            rw     <= shreg[0];
                            sda_oe <= 1'b1;             // ACK
                            state  <= S_ACK_OUT;
                        end else begin
                            state  <= S_WAIT_STOP;      // not for us
                        end
                    K_WADDR: begin
                        ptr    <= shreg;
                        sda_oe <= 1'b1;
                        state  <= S_ACK_OUT;
                    end
                    default: begin                      // K_WDATA
                        we     <= 1'b1;
                        waddr  <= ptr;
                        wdata  <= shreg;
                        ptr    <= ptr + 8'd1;
                        sda_oe <= 1'b1;
                        state  <= S_ACK_OUT;
                    end
                    endcase
                end
            end

            // we hold SDA low during the 9th clock
            S_ACK_OUT:
                if (scl_fall) begin
                    bitcnt <= 4'd0;
                    if (rx_kind == K_ADDR && rw) begin
                        shreg  <= rd_data;              // first read byte
                        sda_oe <= ~rd_data[7];
                        state  <= S_TX;
                    end else begin
                        sda_oe  <= 1'b0;
                        state   <= S_RX;
                        rx_kind <= (rx_kind == K_ADDR) ? K_WADDR : K_WDATA;
                    end
                end

            // send 8 bits, MSB first; next bit goes out after each SCL fall
            S_TX:
                if (scl_fall) begin
                    if (bitcnt == 4'd7) begin
                        sda_oe <= 1'b0;                 // release for master ACK
                        ptr    <= ptr + 8'd1;
                        state  <= S_ACK_IN;
                    end else begin
                        shreg  <= {shreg[6:0], 1'b1};
                        sda_oe <= ~shreg[6];
                        bitcnt <= bitcnt + 4'd1;
                    end
                end

            // master ACK (continue) or NACK (last byte)
            S_ACK_IN: begin
                if (scl_rise)
                    ack_in <= ~sda_f;
                if (scl_fall) begin
                    if (ack_in) begin
                        shreg  <= rd_data;
                        sda_oe <= ~rd_data[7];
                        bitcnt <= 4'd0;
                        state  <= S_TX;
                    end else begin
                        state  <= S_WAIT_STOP;
                    end
                end
            end

            default:
                state <= S_IDLE;
            endcase
        end
    end

endmodule
