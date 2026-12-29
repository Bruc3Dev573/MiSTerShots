`timescale 1ns/1ps
// The real sync mover fed by vga-like timing: at every OSD position the pulses
// must stay out of the picture, and the middle must not move them.
module crt_offset_tb;
logic clk = 0;
always #5 clk = ~clk;
logic signed [4:0] h_step = 0, v_step = 0;
logic [15:0] h_active, h_fp, h_sync, h_bp, v_active, v_fp, v_sync, v_bp;
logic signed [5:0] h_offset;
logic signed [4:0] v_offset;
logic hs_out, vs_out;
crt_offset dut(.clk, .h_step, .v_step, .h_active, .h_fp, .h_bp, .v_fp, .v_bp, .interlaced(1'b0), .h_offset, .v_offset);

int h = 0, v = 0;
wire hb = h >= h_active, vb = v >= v_active;
wire hs = h >= h_active + h_fp && h < h_active + h_fp + h_sync;
wire vs = v >= v_active + v_fp && v < v_active + v_fp + v_sync;
always @(posedge clk)
    if (h == h_active + h_fp + h_sync + h_bp - 1) begin h <= 0; v <= v == v_active + v_fp + v_sync + v_bp - 1 ? 0 : v + 1; end
    else h <= h + 1;
jtframe_resync resync(.clk, .pxl_cen(1'b1), .hs_in(hs), .vs_in(vs), .LVBL(!vb), .LHBL(!hb), .hoffset(h_offset), .voffset(v_offset), .hs_out, .vs_out);

int bad, pulses, first;
logic old, watch = 0;
always @(posedge clk) if (watch) begin
    old <= hs_out;
    // the mover's outputs are two dots late
    if (hs_out && h > 2 && h < h_active) bad <= bad + 1;
    if (vs_out && v > 0 && v < v_active) bad <= bad + 1;
    if (hs_out && !old) begin pulses <= pulses + 1; first <= h; end
end

task run(input [15:0] ha, hf, hs_, hb_, va, vf, vs_, vb_);
    int middle;
    {h_active, h_fp, h_sync, h_bp} = {ha, hf, hs_, hb_};
    {v_active, v_fp, v_sync, v_bp} = {va, vf, vs_, vb_};
    for (int i = 0; i < 3; i++) begin
        h_step = i == 0 ? 5'sd0 : i == 1 ? -5'sd16 : 5'sd15;
        v_step = h_step;
        watch = 0;
        repeat (3 * (ha + hf + hs_ + hb_) * (va + vf + vs_ + vb_)) @(posedge clk);
        bad = 0; pulses = 0; watch = 1;
        repeat ((ha + hf + hs_ + hb_) * (va + vf + vs_ + vb_)) @(posedge clk);
        watch = 0;
        @(posedge clk);
        if (bad != 0) $fatal(1, "%0dx%0d step %0d: sync in the picture for %0d dots", ha, va, h_step, bad);
        if (pulses < va + vf + vs_ + vb_ - 1) $fatal(1, "%0dx%0d step %0d: %0d line pulses", ha, va, h_step, pulses);
        if (i == 0) middle = first;
        else if (i == 1 && first >= middle || i == 2 && first <= middle && first > ha) $fatal(1, "%0dx%0d step %0d did not move", ha, va, h_step);
    end
endtask

initial begin
    run(320, 10, 30, 40, 240, 3, 3, 16);  // little room towards the picture
    run(512, 39, 50, 81, 224, 12, 3, 23); // SNES
    run(320, 8, 28, 28, 224, 16, 3, 21);  // Neo Geo
    run(640, 20, 60, 80, 240, 3, 3, 16);  // the gallery
    $display("PASS crt_offset");
    $finish;
end
endmodule
