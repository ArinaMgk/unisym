// ASCII SystemVerilog TAB4 LF
// Docutitle: Encoder
// Codifiers: @ArinaMgk

package encoder_pkg

function automatic void encode_fn
// Template
#(
	parameter bit[1:0] 
		PRIVILEGE = 2'b10,// 00 or 11 for nonprivileged, 10 for MSB-preferred, 01 for LSB-preferred
	parameter int unsigned
		ERRORCODE = 32'hBADC0DE,
	parameter int unsigned
		INN_BITS = 8,
	parameter int unsigned
		OUT_BITS = 3
)
// Argument
(
	output logic [OUT_BITS-1:0] out,
	//
	input        [INN_BITS-1:0] inn
);
	logic [OUT_BITS-1:0] res;
	begin
		res = ERRORCODE[OUT_BITS-1:0];
		case (PRIVILEGE)
		2'b01: begin // LSB
			for (int i = 0; i < INN_BITS; i++) begin
				if (inn[i]) begin res = i[OUT_BITS-1:0]; break; end
			end
		end
		2'b10: begin // MSB
			for (int i = INN_BITS-1; i >= 0; i--) begin
				if (inn[i]) begin res = i[OUT_BITS-1:0]; break; end
			end
		end
		default: begin // nonprivileged one-hot
			automatic logic found    = 1'b0;
			automatic logic multiple = 1'b0;
			for (int i = 0; i < INN_BITS; i++) begin
				if (inn[i]) begin
					if (found) multiple = 1'b1;
					else begin
						found = 1'b1;
						res   = i[OUT_BITS-1:0];
					end
				end
			end
			if (multiple)
				res = ERRORCODE[OUT_BITS-1:0];
		end
		endcase
		out = res;
	end
endfunction

endpackage


module encoder
// Template
#(
	parameter bit[1:0] 
		PRIVILEGE = 2'b10,// 00 or 11 for nonprivileged, 10 for MSB-preferred, 01 for LSB-preferred
	parameter int unsigned
		ERRORCODE = 32'hBADC0DE,
	parameter int unsigned
		INN_BITS = 8,
	parameter int unsigned
		OUT_BITS = 3
)
// Argument
(
	output logic [OUT_BITS-1:0] out,
	//
	input        [INN_BITS-1:0] inn
);

initial begin
	if (OUT_BITS < (INN_BITS > 1 ? $clog2(INN_BITS) : 1))
		$error("OUT_BITS=%0d too small for INN_BITS=%0d", OUT_BITS, INN_BITS);
end

always_comb begin
	encoder_pkg::encode_fn #(
		.PRIVILEGE(PRIVILEGE),
		.ERRORCODE(ERRORCODE),
		.INN_BITS(INN_BITS),
		.OUT_BITS(OUT_BITS)
	) (out, inn);
end

endmodule
