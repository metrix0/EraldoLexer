#pragma once

// Non-keyword token codes
enum {
	ID = 1024,
	UINT,
	FLT,
	LEQ,
	NEQ,
	GEQ,
	ASGN, // := right-associative assignment operator
	BADTOKEN,
};
