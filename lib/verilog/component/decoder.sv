// ASCII SystemVerilog TAB4 LF
// Docutitle: Decoder
// Codifiers: @ArinaMgk

package decoder_pkg

function automatic void decode_fn
// Template
#(
	parameter int unsigned
		INN_BITS = 3,
	parameter int unsigned
		OUT_BITS = 8
)
// Argument
(
	output logic [OUT_BITS-1:0] out,
	//
	input        [INN_BITS-1:0] inn
);
	begin
		out = OUT_BITS'(1) << inn;
		// out = {{(OUT_BITS-1){1'b0}}, 1'b1} << inn;
	end
endfunction

endpackage


module decoder
// Template
#(
	parameter int unsigned
		INN_BITS = 3,
	parameter int unsigned
		OUT_BITS = 8
)
// Argument
(
	output logic [OUT_BITS-1:0] out,
	//
	input        [INN_BITS-1:0] inn
);

initial begin
	if (OUT_BITS != (32'd1 << INN_BITS))
		$error("OUT_BITS=%0d should be 2^INN_BITS=%0d", OUT_BITS, 1 << INN_BITS);
end

always_comb
	decoder_pkg::decode_fn #(
		.INN_BITS(INN_BITS),
		.OUT_BITS(OUT_BITS)
	) (out, inn);

endmodule