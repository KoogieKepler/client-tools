// ======================================================================
//
// FloatingPointUnit.cpp
// copyright 1999 Bootprint Entertainment
// copyright 2001 Sony Online Entertainment
//
// ======================================================================

#include "sharedFoundation/FirstSharedFoundation.h"
#include "sharedFoundation/FloatingPointUnit.h"

#include "sharedFoundation/ConfigSharedFoundation.h"

// ======================================================================

int                          FloatingPointUnit::updateNumber;
ushort                       FloatingPointUnit::status;
FloatingPointUnit::Precision FloatingPointUnit::precision;
FloatingPointUnit::Rounding  FloatingPointUnit::rounding;
bool                         FloatingPointUnit::exceptionEnabled[E_max];

// ======================================================================

const WORD PRECISION_MASK        = BINARY4(0000,0011,0000,0000);
const WORD PRECISION_24          = BINARY4(0000,0000,0000,0000);
const WORD PRECISION_53          = BINARY4(0000,0010,0000,0000);
const WORD PRECISION_64          = BINARY4(0000,0011,0000,0000);

const WORD ROUND_MASK            = BINARY4(0000,1100,0000,0000);
const WORD ROUND_NEAREST         = BINARY4(0000,0000,0000,0000);
const WORD ROUND_CHOP            = BINARY4(0000,1100,0000,0000);
const WORD ROUND_DOWN            = BINARY4(0000,0100,0000,0000);
const WORD ROUND_UP              = BINARY4(0000,1000,0000,0000);

const WORD EXCEPTION_PRECISION   = BINARY4(0000,0000,0010,0000);
const WORD EXCEPTION_UNDERFLOW   = BINARY4(0000,0000,0001,0000);
const WORD EXCEPTION_OVERFLOW    = BINARY4(0000,0000,0000,1000);
const WORD EXCEPTION_ZERO_DIVIDE = BINARY4(0000,0000,0000,0100);
const WORD EXCEPTION_DENORMAL    = BINARY4(0000,0000,0000,0010);
const WORD EXCEPTION_INVALID     = BINARY4(0000,0000,0000,0001);
const WORD EXCEPTION_ALL         = BINARY4(0000,0000,0011,1111);

// ======================================================================
// x64: _controlfp_s uses _MCW_* / _EM_* bit layout, which is different
// from the x87 control-word bit layout used in the constants above.
// These two helpers translate between the formats so the rest of the code
// can continue to use the x87 bit constants unchanged.
//
// x87 control word bit mapping (hardware):
//   bits  5:0  = exception masks (INVALID,DENORMAL,ZERODIV,OVERFLOW,UNDERFLOW,PRECISION)
//   bits  9:8  = precision control (00=24-bit, 10=53-bit, 11=64-bit)
//   bits 11:10 = rounding control  (00=nearest, 01=down, 10=up, 11=chop)
//
// _controlfp_s on x64 (_MCW_EM = 0x0008001F, _MCW_RC = 0x00000300):
//   _EM_INVALID    = 0x00000010  (x87 bit 0)
//   _EM_DENORMAL   = 0x00080000  (no x87 equivalent bit — maps bit 1)
//   _EM_ZERODIVIDE = 0x00000008  (x87 bit 2)
//   _EM_OVERFLOW   = 0x00000004  (x87 bit 3)
//   _EM_UNDERFLOW  = 0x00000002  (x87 bit 4)
//   _EM_INEXACT    = 0x00000001  (x87 bit 5, called PRECISION above)
//   _RC_NEAR       = 0x00000000  RC bits 9:8 = 00
//   _RC_DOWN       = 0x00000100  RC bits 9:8 = 01
//   _RC_UP         = 0x00000200  RC bits 9:8 = 10
//   _RC_CHOP       = 0x00000300  RC bits 9:8 = 11

#ifdef _WIN64

static unsigned int x87ToMCW(WORD x87)
{
    unsigned int mcw = 0;

    // Exception mask bits (set = masked/disabled in both formats)
    if (x87 & EXCEPTION_INVALID)    mcw |= _EM_INVALID;
    if (x87 & EXCEPTION_DENORMAL)   mcw |= _EM_DENORMAL;
    if (x87 & EXCEPTION_ZERO_DIVIDE) mcw |= _EM_ZERODIVIDE;
    if (x87 & EXCEPTION_OVERFLOW)   mcw |= _EM_OVERFLOW;
    if (x87 & EXCEPTION_UNDERFLOW)  mcw |= _EM_UNDERFLOW;
    if (x87 & EXCEPTION_PRECISION)  mcw |= _EM_INEXACT;

    // Rounding control (bits 11:10 of x87 → _RC_* values)
    WORD roundBits = x87 & ROUND_MASK;
    if      (roundBits == ROUND_DOWN)    mcw |= _RC_DOWN;
    else if (roundBits == ROUND_UP)      mcw |= _RC_UP;
    else if (roundBits == ROUND_CHOP)    mcw |= _RC_CHOP;
    else                                 mcw |= _RC_NEAR;

    // Precision control does not exist on x64 SSE2 — omit _MCW_PC entirely.

    return mcw;
}

static WORD mcwToX87(unsigned int mcw)
{
    WORD x87 = 0;

    // Exception mask bits
    if (mcw & _EM_INVALID)    x87 |= EXCEPTION_INVALID;
    if (mcw & _EM_DENORMAL)   x87 |= EXCEPTION_DENORMAL;
    if (mcw & _EM_ZERODIVIDE) x87 |= EXCEPTION_ZERO_DIVIDE;
    if (mcw & _EM_OVERFLOW)   x87 |= EXCEPTION_OVERFLOW;
    if (mcw & _EM_UNDERFLOW)  x87 |= EXCEPTION_UNDERFLOW;
    if (mcw & _EM_INEXACT)    x87 |= EXCEPTION_PRECISION;

    // Rounding control
    unsigned int rc = mcw & _MCW_RC;
    if      (rc == _RC_DOWN) x87 |= ROUND_DOWN;
    else if (rc == _RC_UP)   x87 |= ROUND_UP;
    else if (rc == _RC_CHOP) x87 |= ROUND_CHOP;
    else                     x87 |= ROUND_NEAREST;

    return x87;
}

#endif // _WIN64

// ======================================================================

void FloatingPointUnit::install(void)
{
	precision = P_24;
	rounding  = R_roundToNearestOrEven;
	memset(exceptionEnabled, 0, sizeof(exceptionEnabled));

	// preserve all other bits
	status  = getControlWord();
	status &= ~(PRECISION_MASK | ROUND_MASK | EXCEPTION_ALL);

	// set to single precision, rounding, and all exceptions masked
	status |= PRECISION_24 | ROUND_NEAREST | EXCEPTION_ALL;

	// check the config platform flags to see if we should enable some exceptions
	if (ConfigSharedFoundation::getFpuExceptionPrecision())
	{
		exceptionEnabled[E_precision] = true;
		status &= ~EXCEPTION_PRECISION;
	}

	if (ConfigSharedFoundation::getFpuExceptionUnderflow())
	{
		exceptionEnabled[E_underflow] = true;
		status &= ~EXCEPTION_UNDERFLOW;
	}

	if (ConfigSharedFoundation::getFpuExceptionOverflow())
	{
		exceptionEnabled[E_overflow] = true;
		status &= ~EXCEPTION_OVERFLOW;
	}

	if (ConfigSharedFoundation::getFpuExceptionZeroDivide())
	{
		exceptionEnabled[E_zeroDivide] = true;
		status &= ~EXCEPTION_ZERO_DIVIDE;
	}

	if (ConfigSharedFoundation::getFpuExceptionDenormal())
	{
		exceptionEnabled[E_denormal] = true;
		status &= ~EXCEPTION_DENORMAL;
	}

	if (ConfigSharedFoundation::getFpuExceptionInvalid())
	{
		exceptionEnabled[E_invalid] = true;
		status &= ~EXCEPTION_INVALID;
	}

	setControlWord(status);
}

// ----------------------------------------------------------------------

void FloatingPointUnit::update(void)
{
	WORD currentStatus = getControlWord();

	if (currentStatus != status)
	{
//		DEBUG_REPORT_LOG_PRINT(true, ("FPU: update=%d, in mode=%04x, should be in mode=%04x\n", updateNumber, static_cast<int>(currentStatus), static_cast<int>(status)));
		setControlWord(status);
	}

	++updateNumber;
}

// ----------------------------------------------------------------------

WORD FloatingPointUnit::getControlWord(void)
{
	unsigned int controlWord = 0;
	_controlfp_s(&controlWord, 0, 0);
#ifdef _WIN64
	// _controlfp_s returns _MCW_* format on x64; translate back to x87 format
	// so the rest of the code can use the x87 bit constants unchanged.
	return mcwToX87(controlWord);
#else
	return static_cast<WORD>(controlWord);
#endif
}

// ----------------------------------------------------------------------

void FloatingPointUnit::setControlWord(WORD controlWord)
{
#ifdef _WIN64
	// x64 uses SSE2; _controlfp_s expects _MCW_*/_EM_* bit format, not raw x87.
	// Translate the x87-format value and apply only the bits that exist on x64
	// (exception masks + rounding; precision control _MCW_PC does not exist).
	unsigned int mcw = x87ToMCW(controlWord);
	unsigned int cw  = 0;
	_controlfp_s(&cw, mcw, _MCW_EM | _MCW_RC);
#else
	unsigned int cw = controlWord;
	_controlfp_s(&cw, cw, 0xFFFFFFFF);
#endif
}

// ----------------------------------------------------------------------

void FloatingPointUnit::setPrecision(Precision newPrecision)
{
	WORD bits = 0;

	switch (precision)
	{
		case P_24:
			bits = PRECISION_24;
			break;

		case P_53:
			bits = PRECISION_53;
			break;

		case P_64:
			bits = PRECISION_64;
			break;

		case P_max:
		default:
			DEBUG_FATAL(true, ("bad case"));
	}

	// record the current state
	precision = newPrecision;

	// set the proper bit pattern
	status &= ~PRECISION_MASK;
	status |= bits;

	// slam it into the FPU
	setControlWord(status);
}

// ----------------------------------------------------------------------

void FloatingPointUnit::setRounding(Rounding newRounding)
{
	WORD bits = 0;

	switch (newRounding)
	{
		case R_roundToNearestOrEven:
			bits = ROUND_NEAREST;
			break;

		case R_chop:
			bits = ROUND_CHOP;
			break;

		case R_roundDown:
			bits = ROUND_DOWN;
			break;

		case R_roundUp:
			bits = ROUND_UP;
			break;

		case R_max:
		default:
			DEBUG_FATAL(true, ("bad case"));
	}

	// record the current state
	rounding = newRounding;

	// set the proper bit pattern
	status &= ~ROUND_MASK;
	status |= bits;

	// slam it into the FPU
	setControlWord(status);
}

// ----------------------------------------------------------------------

void FloatingPointUnit::setExceptionEnabled(Exception exception, bool enabled)
{
	WORD bits = 0;

	switch (exception)
	{
		case E_precision:
			bits = EXCEPTION_PRECISION;
			break;

		case E_underflow:
			bits = EXCEPTION_UNDERFLOW;
			break;

		case E_overflow:
			bits = EXCEPTION_OVERFLOW;
			break;

		case E_zeroDivide:
			bits = EXCEPTION_ZERO_DIVIDE;
			break;

		case E_denormal:
			bits = EXCEPTION_DENORMAL;
			break;

		case E_invalid:
			bits = EXCEPTION_INVALID;
			break;

		case E_max:
		default:
			DEBUG_FATAL(true, ("bad case"));
	}

	// record the current state
	exceptionEnabled[exception] = enabled;

	// twiddle the bit appropriately.  these bits masks, so set the bit to disable the exception, clear the bit to enable it.
	if (enabled)
		status &= ~bits;
	else
		status |= bits;

	// slam it into the FPU
	setControlWord(status);
}

// ======================================================================
