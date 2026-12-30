// Exchange with the gallery program on the ARM through the core's DDR memory,
// once per frame in vertical blanking.
//
// 0x40, written by the core:
//   [15:0] last request taken  [16] it was rejected  [17] OSD open
//   [18] showing the program's picture
//   [29:21] last key pressed, PS/2 set 2 with the E0 flag on top  [31:30] its count
//   [47:32] pad buttons  [63:48] frame counter
//
// 0x80, five words written by the program, the first one last:
//   0: [15:0] request number  [31:16] 0x5355  [59:32] picture offset  [60] new timing
//   1: H active, front porch, sync, back porch (16 bits each)
//   2: V active, front porch, sync, back porch
//   3: [31:0] pixel clock in Hz  [63:32] PLL K
//   4: PLL M0, M1, C0, C1, clocks per pixel (8 bits each)  [40] interlaced
//      [55:48] [63:56] width and height of the picture's shape, 0 for 4:3
//
// The memory outlives the core, so the request found first is only noted: the
// program goes on from the number the core reports.
module shots_mailbox (
    input  logic        clk,
    input  logic        reset,
    input  logic        start,
    output logic        busy,
    output logic        done,      // one clock, with take and new_timing valid
    output logic        take,
    output logic        new_timing,

    input  logic [15:0] pad,
    input  logic [10:0] key,          // hps_io ps2_key: toggle, pressed, E0, code
    input  logic        osd,
    input  logic        active,

    output logic [27:1] mem_addr,
    output logic [63:0] mem_din,
    output logic        mem_rd,
    output logic  [7:0] mem_burst,
    output logic        mem_wr,
    input  logic [63:0] mem_dout,
    input  logic        mem_busy,
    input  logic        mem_dready,

    output logic [27:0] offset,
    output logic [15:0] h_active, h_fp, h_sync, h_bp,
    output logic [15:0] v_active, v_fp, v_sync, v_bp,
    output logic  [7:0] pll_m0, pll_m1, pll_c0, pll_c1, ce_pix,
    output logic [31:0] pll_k,
    output logic        interlaced,
    output logic  [7:0] aspect_x, aspect_y
);

localparam logic [27:0] STATUS = 28'h40, REQUEST = 28'h80;
localparam logic [2:0]  WORDS = 3'd5;

typedef enum logic [2:0] {IDLE, WRITE, READ, DECIDE, SUM, LIMITS, CHECK} state_t;
state_t state = IDLE;

logic [63:0] word [WORDS];
logic  [2:0] index;
logic        primed, rejected;
logic [15:0] last, frame;
logic [17:0] h_total;
logic [31:0] pixels;
logic [33:0] clock_min, clock_max;
logic [31:0] clock_hz;
logic        key_toggle;
logic  [1:0] key_count = 2'd0;
logic  [8:0] key_last = 9'd0;

assign busy = state != IDLE;
assign mem_burst = 8'(WORDS);
assign mem_din = {frame, pad, key_count, key_last, 2'b00, active, osd, rejected, last};

assign offset = word[0][59:32];
assign {h_bp, h_sync, h_fp, h_active} = word[1];
assign {v_bp, v_sync, v_fp, v_active} = word[2];
assign {pll_k, clock_hz} = word[3];
assign {interlaced, ce_pix, pll_c1, pll_c0, pll_m1, pll_m0} = word[4][40:0];
assign {aspect_y, aspect_x} = word[4][63:48];

always_ff @(posedge clk) begin
    key_toggle <= key[10];
    if (key_toggle != key[10] && key[9]) begin
        key_last <= key[8:0];
        key_count <= key_count + 1'b1;
    end
end

always_ff @(posedge clk) begin
    done <= 1'b0;

    if (reset) begin
        state <= IDLE;
        primed <= 1'b0;
        rejected <= 1'b0;
        last <= 16'd0;
        frame <= 16'd0;
        mem_rd <= 1'b0;
        mem_wr <= 1'b0;
    end else case (state)
        IDLE: if (start) begin
            frame <= frame + 1'b1;
            take <= 1'b0;
            new_timing <= 1'b0;
            mem_addr <= STATUS[27:1];
            mem_wr <= 1'b1;
            state <= WRITE;
        end

        WRITE: if (!mem_busy) begin
            mem_wr <= 1'b0;
            mem_addr <= REQUEST[27:1];
            mem_rd <= 1'b1;
            index <= 3'd0;
            state <= READ;
        end

        READ: begin
            if (mem_busy) mem_rd <= 1'b0;
            if (mem_dready) begin
                word[index] <= mem_dout;
                index <= index + 1'b1;
                if (index == WORDS - 1'b1) state <= DECIDE;
            end
        end

        DECIDE: begin
            mem_rd <= 1'b0;
            primed <= 1'b1;
            if (!primed || word[0][31:16] != 16'h5355) begin
                if (!primed) last <= word[0][15:0];
                done <= 1'b1;
                state <= IDLE;
            end else if (word[0][15:0] == last) begin
                done <= 1'b1;
                state <= IDLE;
            end else begin
                last <= word[0][15:0];
                rejected <= 1'b0;
                if (word[0][60]) begin
                    state <= SUM;
                end else begin
                    take <= 1'b1;
                    done <= 1'b1;
                    state <= IDLE;
                end
            end
        end

        SUM: begin
            h_total <= 18'(h_active) + h_fp + h_sync + h_bp;
            pixels <= h_active * v_active;
            state <= LIMITS;
        end

        // 15 kHz on every output: with HDMI and VGA together the analog one
        // carries this timing too
        LIMITS: begin
            clock_min <= h_total * 34'd14000;
            clock_max <= h_total * 34'd17000;
            state <= CHECK;
        end

        CHECK: begin
            if (clock_hz >= clock_min && clock_hz <= clock_max &&
                h_total < 18'd1600 && pixels != 0 && pixels <= 32'd679680 && // 1180 x 576
                h_fp != 0 && h_sync != 0 && h_bp != 0 &&
                v_fp != 0 && v_sync != 0 && v_bp != 0 && ce_pix >= 8'd4) begin
                take <= 1'b1;
                new_timing <= 1'b1;
            end else begin
                rejected <= 1'b1;
            end
            done <= 1'b1;
            state <= IDLE;
        end

        default: state <= IDLE;
    endcase
end

endmodule
