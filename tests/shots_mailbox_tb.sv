`timescale 1ns/1ps
// The exchange through the real DDR port, against a memory that is busy and late.
module shots_mailbox_tb;
logic clk = 0, reset = 1, start = 0;
always #5 clk = ~clk;

logic busy, done, take, new_timing, osd = 0, active = 0, interlaced;
logic [15:0] pad = 0;
logic [10:0] key = 0;
logic [27:1] mem_addr;
logic [63:0] mem_din, mem_dout;
logic mem_rd, mem_wr, mem_busy, mem_dready;
logic [7:0] mem_burst;
logic [27:0] offset;
logic [15:0] h_active, h_fp, h_sync, h_bp, v_active, v_fp, v_sync, v_bp;
logic [7:0] pll_m0, pll_m1, pll_c0, pll_c1, ce_pix, aspect_x, aspect_y;
logic [31:0] pll_k;
shots_mailbox dut(.*);

logic ram_busy = 0, ready = 0, rd, we;
logic [28:0] addr;
logic [63:0] din, dout = 0;
logic [7:0] be, burst;
ddram ddram(.DDRAM_CLK(clk), .DDRAM_BUSY(ram_busy), .DDRAM_BURSTCNT(burst), .DDRAM_ADDR(addr),
    .DDRAM_DOUT(dout), .DDRAM_DOUT_READY(ready), .DDRAM_RD(rd), .DDRAM_DIN(din), .DDRAM_BE(be), .DDRAM_WE(we),
    .mem_addr, .mem_dout, .mem_din, .mem_rd, .mem_burst, .mem_wr, .mem_busy, .mem_dready);

logic [63:0] ram [0:31];
int left = 0, at = 0, delay = 0, seen = 0;
always @(posedge clk) begin
    // like the HPS port: no wait request while read data is on its way
    ram_busy <= left == 0 && !(rd && !ram_busy) && $urandom_range(3) == 0;
    ready <= 0;
    if (!ram_busy && (rd || we) && addr[28:5] != 24'h300000) $fatal(1, "access outside the exchange at %h", {addr, 3'b0});
    if (we && !ram_busy) ram[addr[4:0]] <= din;
    if (rd && !ram_busy) begin left <= int'(burst); at <= int'(addr[4:0]); delay <= $urandom_range(9); end
    else if (delay != 0) delay <= delay - 1;
    else if (left != 0 && !ram_busy) begin dout <= ram[at]; ready <= 1; at <= at + 1; left <= left - 1; end
    if (done) seen <= seen + 1;
end

wire [63:0] status = ram[8];
logic took, timed;
always @(posedge clk) if (done) {took, timed} <= {take, new_timing};

task frame;
    int count0;
    count0 = seen;
    @(negedge clk); start = 1; @(negedge clk); start = 0;
    repeat (400) if (seen == count0) @(negedge clk);
    if (seen != count0 + 1) $fatal(1, "exchange did not end");
    @(negedge clk);
endtask

task request(input [15:0] number, input timing, input [27:0] where, input [31:0] hz);
    ram[17] = {16'd81, 16'd50, 16'd39, 16'd512};
    ram[18] = {16'd23, 16'd3, 16'd12, 16'd224};
    ram[19] = {32'h12345678, hz};
    ram[20] = {8'd160, 8'd240, 7'd0, 1'b0, 8'd8, 8'd2, 8'd3, 8'd4, 8'd5};
    ram[16] = {3'd0, timing, where, 16'h5355, number};
endtask

initial begin
    request(16'd700, 1, 28'h100000, 32'd10738636); // left by an earlier run
    repeat (3) @(negedge clk); reset = 0;
    pad = 16'h0811;
    frame;
    if (took) $fatal(1, "old request taken");
    frame;
    if (status[15:0] != 700 || status[47:32] != 16'h0811 || status[63:48] != 2) $fatal(1, "status %h", status);

    request(16'd701, 1, 28'h100000, 32'd10738636);
    frame;
    if (!took || !timed || offset != 28'h100000 || h_active != 512 || h_bp != 81 || v_active != 224 ||
        v_fp != 12 || pll_k != 32'h12345678 || {pll_m0, pll_m1, pll_c0, pll_c1, ce_pix} != 40'h0504030208 || interlaced ||
        aspect_x != 240 || aspect_y != 160)
        $fatal(1, "15 kHz timing not taken");
    frame;
    if (took) $fatal(1, "request taken twice");
    if (status[15:0] != 701 || status[16]) $fatal(1, "request not reported");

    request(16'd702, 0, 28'h0, 0);
    frame;
    if (!took || timed || offset != 0) $fatal(1, "picture change not taken");

    request(16'd703, 1, 0, 32'd21477272); // 31 kHz
    frame;
    if (took) $fatal(1, "31 kHz taken");
    frame;
    if (status[15:0] != 703 || !status[16]) $fatal(1, "31 kHz not reported as rejected");

    request(16'd704, 1, 0, 32'd15093750); // 720x576 interlaced
    ram[17] = {16'd108, 16'd71, 16'd67, 16'd720};
    ram[18] = {16'd38, 16'd6, 16'd5, 16'd576};
    ram[20][40] = 1;
    frame;
    if (!took || !timed || h_active != 720 || v_active != 576 || !interlaced) $fatal(1, "720x576 not taken");
    request(16'd707, 1, 0, 32'd24718750); // the widest
    ram[17] = {16'd176, 16'd116, 16'd110, 16'd1180};
    ram[18] = {16'd38, 16'd6, 16'd5, 16'd576};
    frame;
    if (!took || !timed) $fatal(1, "1180x576 not taken");
    request(16'd708, 1, 0, 32'd24718750);
    ram[17] = {16'd176, 16'd116, 16'd110, 16'd1180};
    ram[18] = {16'd38, 16'd6, 16'd5, 16'd600};
    frame;
    if (took) $fatal(1, "1180x600 taken");

    request(16'd705, 1, 0, 32'd10738636);
    ram[17][31:16] = 0; // no front porch
    frame;
    if (took) $fatal(1, "timing without a front porch taken");

    request(16'd706, 1, 0, 32'd10738636);
    ram[16][31:16] = 16'h1234; // not the program
    frame;
    if (took) $fatal(1, "request without its mark taken");

    @(negedge clk); key = {1'b1, 1'b1, 1'b0, 8'h1C};
    repeat (3) @(negedge clk); key = {1'b0, 1'b0, 1'b0, 8'h1C}; // released: not counted
    repeat (3) @(negedge clk); key = {1'b1, 1'b1, 1'b1, 8'h75};
    osd = 1; active = 1;
    frame; frame;
    if (status[29:21] != 9'h175 || status[31:30] != 2 || !status[17] || !status[18]) $fatal(1, "keyboard, OSD or picture flag wrong: %h", status);
    $display("PASS shots_mailbox");
    $finish;
end
initial begin #1000000; $fatal(1, "timeout"); end
endmodule
