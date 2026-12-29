// CRT position from the OSD, kept inside the blanking of the current timing:
// a sync pulse moved into the picture would cut it and upset the display.
// Pictures of 480 dots or more move two dots per step, the same distance on
// the screen as the narrower ones.
module crt_offset (
    input  logic               clk,
    input  logic signed [4:0]  h_step,
    input  logic signed [4:0]  v_step,
    input  logic        [15:0] h_active, h_fp, h_bp,
    input  logic        [15:0] v_fp, v_bp,
    input  logic               interlaced,   // vertical porches count both fields
    output logic signed [5:0]  h_offset,
    output logic signed [4:0]  v_offset
);

logic signed [6:0] h_want, h_min, h_max;
logic signed [5:0] v_min, v_max;
logic [15:0] v_front, v_back;

always_ff @(posedge clk) begin
    h_want <= h_active >= 16'd480 ? 7'(h_step) <<< 1 : 7'(h_step);
    h_min <= h_fp > 16'd33 ? -7'sd32 : h_fp > 16'd2 ? 7'sd2 - $signed({1'b0, h_fp[5:0]}) : 7'sd0;
    h_max <= h_bp > 16'd38 ? 7'sd30 : h_bp > 16'd8 ? $signed({1'b0, h_bp[5:0]}) - 7'sd8 : 7'sd0;
    h_offset <= 6'(h_want < h_min ? h_min : h_want > h_max ? h_max : h_want);

    v_front <= v_fp >> interlaced;
    v_back <= v_bp >> interlaced;
    v_min <= v_front > 16'd16 ? -6'sd16 : v_front > 16'd1 ? 6'sd1 - $signed({1'b0, v_front[4:0]}) : 6'sd0;
    v_max <= v_back > 16'd16 ? 6'sd15 : v_back > 16'd2 ? $signed({1'b0, v_back[4:0]}) - 6'sd2 : 6'sd0;
    v_offset <= 5'(v_step < v_min ? v_min : v_step > v_max ? v_max : v_step);
end

endmodule
