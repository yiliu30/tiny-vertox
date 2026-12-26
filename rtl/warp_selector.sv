// Two-warp round-robin selector.
// A grant is a combinational proposal. Only fire_o consumes it.
module warp_selector (
    input  logic       clk_i,
    input  logic       rst_ni,
    input  logic [1:0] eligible_i,
    input  logic       accept_i,
    output logic       grant_valid_o,
    output logic       grant_wid_o,
    output logic       fire_o
);
    logic next_warp;

    // Combinational logic: try the preferred warp, then the other.
    always_comb begin
        grant_valid_o = 1'b0;
        grant_wid_o   = 1'b0;

        if (rst_ni) begin
            if (eligible_i[next_warp]) begin
                grant_valid_o = 1'b1;
                grant_wid_o   = next_warp;
            end else if (eligible_i[!next_warp]) begin
                grant_valid_o = 1'b1;
                grant_wid_o   = ~next_warp;
            end
        end

        fire_o = grant_valid_o && accept_i;
    end

    // Sequential logic: advance only on the rising edge of an accepted grant.
    // Active-low synchronous reset initializes priority to warp 0.
    always_ff @(posedge clk_i) begin
        if (!rst_ni)
            next_warp <= 1'b0;
        else if (fire_o)
            next_warp <= ~grant_wid_o;
    end
endmodule
