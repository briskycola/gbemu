#include "Core/CPU/CPU.hpp"

// Credit: jgilchrist
// https://raw.githubusercontent.com/jgilchrist/gbemu/refs/heads/master/src/cpu/opcode_mapping.cc
//
// Game Boy opcode reference
// https://www.pastraiser.com/cpu/gameboy/gameboy_opcodes.html

/**
 * This section contains functions which map to actual opcodes which are executed
 * by the Gameboy's processor.
 */

void CPU::opcode00() { opcodeNop(); }
void CPU::opcode01() { opcodeLd(registerBC); }
void CPU::opcode02() { opcodeLd(Address(registerBC), registerA); }
void CPU::opcode03() { opcodeInc(registerBC); }
void CPU::opcode04() { opcodeInc(registerB); }
void CPU::opcode05() { opcodeDec(registerB); }
void CPU::opcode06() { opcodeLd(registerB); }
void CPU::opcode07() { opcodeRlca(); }
void CPU::opcode08() { uint16_t word = getWordFromPC(); opcodeLd(Address(word), sp); }
void CPU::opcode09() { opcodeAddHL(registerBC); }
void CPU::opcode0A() { opcodeLd(registerA, Address(registerBC)); }
void CPU::opcode0B() { opcodeDec(registerBC); }
void CPU::opcode0C() { opcodeInc(registerC); }
void CPU::opcode0D() { opcodeDec(registerC); }
void CPU::opcode0E() { opcodeLd(registerC); }
void CPU::opcode0F() { opcodeRrca(); }
void CPU::opcode10() { opcodeStop(); }
void CPU::opcode11() { opcodeLd(registerDE); }
void CPU::opcode12() { opcodeLd(Address(registerDE), registerA); }
void CPU::opcode13() { opcodeInc(registerDE); }
void CPU::opcode14() { opcodeInc(registerD); }
void CPU::opcode15() { opcodeDec(registerD); }
void CPU::opcode16() { opcodeLd(registerD); }
void CPU::opcode17() { opcodeRla(); }
void CPU::opcode18() { opcodeJr(); }
void CPU::opcode19() { opcodeAddHL(registerDE); }
void CPU::opcode1A() { opcodeLd(registerA, Address(registerDE)); }
void CPU::opcode1B() { opcodeDec(registerDE); }
void CPU::opcode1C() { opcodeInc(registerE); }
void CPU::opcode1D() { opcodeDec(registerE); }
void CPU::opcode1E() { opcodeLd(registerE); }
void CPU::opcode1F() { opcodeRra(); }
void CPU::opcode20() { opcodeJr(Condition::NZ); }
void CPU::opcode21() { opcodeLd(registerHL); }
void CPU::opcode22() { opcodeLdi(Address(registerHL), registerA); }
void CPU::opcode23() { opcodeInc(registerHL); }
void CPU::opcode24() { opcodeInc(registerH); }
void CPU::opcode25() { opcodeDec(registerH); }
void CPU::opcode26() { opcodeLd(registerH); }
void CPU::opcode27() { opcodeDaa(); }
void CPU::opcode28() { opcodeJr(Condition::Z); }
void CPU::opcode29() { opcodeAddHL(registerHL); }
void CPU::opcode2A() { opcodeLdi(registerA, Address(registerHL)); }
void CPU::opcode2B() { opcodeDec(registerHL); }
void CPU::opcode2C() { opcodeInc(registerL); }
void CPU::opcode2D() { opcodeDec(registerL); }
void CPU::opcode2E() { opcodeLd(registerL); }
void CPU::opcode2F() { opcodeCpl(); }
void CPU::opcode30() { opcodeJr(Condition::NC); }
void CPU::opcode31() { opcodeLd(sp); }
void CPU::opcode32() { opcodeLdd(Address(registerHL), registerA); }
void CPU::opcode33() { opcodeInc(sp); }
void CPU::opcode34() { opcodeInc(Address(registerHL)); }
void CPU::opcode35() { opcodeDec(Address(registerHL)); }
void CPU::opcode36() { opcodeLd(Address(registerHL)); }
void CPU::opcode37() { opcodeScf(); }
void CPU::opcode38() { opcodeJr(Condition::C); }
void CPU::opcode39() { opcodeAddHL(sp); }
void CPU::opcode3A() { opcodeLdd(registerA, Address(registerHL)); }
void CPU::opcode3B() { opcodeDec(sp); }
void CPU::opcode3C() { opcodeInc(registerA); }
void CPU::opcode3D() { opcodeDec(registerA); }
void CPU::opcode3E() { opcodeLd(registerA); }
void CPU::opcode3F() { opcodeCcf(); }
void CPU::opcode40() { opcodeLd(registerB, registerB); }
void CPU::opcode41() { opcodeLd(registerB, registerC); }
void CPU::opcode42() { opcodeLd(registerB, registerD); }
void CPU::opcode43() { opcodeLd(registerB, registerE); }
void CPU::opcode44() { opcodeLd(registerB, registerH); }
void CPU::opcode45() { opcodeLd(registerB, registerL); }
void CPU::opcode46() { opcodeLd(registerB, Address(registerHL)); }
void CPU::opcode47() { opcodeLd(registerB, registerA); }
void CPU::opcode48() { opcodeLd(registerC, registerB); }
void CPU::opcode49() { opcodeLd(registerC, registerC); }
void CPU::opcode4A() { opcodeLd(registerC, registerD); }
void CPU::opcode4B() { opcodeLd(registerC, registerE); }
void CPU::opcode4C() { opcodeLd(registerC, registerH); }
void CPU::opcode4D() { opcodeLd(registerC, registerL); }
void CPU::opcode4E() { opcodeLd(registerC, Address(registerHL)); }
void CPU::opcode4F() { opcodeLd(registerC, registerA); }
void CPU::opcode50() { opcodeLd(registerD, registerB); }
void CPU::opcode51() { opcodeLd(registerD, registerC); }
void CPU::opcode52() { opcodeLd(registerD, registerD); }
void CPU::opcode53() { opcodeLd(registerD, registerE); }
void CPU::opcode54() { opcodeLd(registerD, registerH); }
void CPU::opcode55() { opcodeLd(registerD, registerL); }
void CPU::opcode56() { opcodeLd(registerD, Address(registerHL)); }
void CPU::opcode57() { opcodeLd(registerD, registerA); }
void CPU::opcode58() { opcodeLd(registerE, registerB); }
void CPU::opcode59() { opcodeLd(registerE, registerC); }
void CPU::opcode5A() { opcodeLd(registerE, registerD); }
void CPU::opcode5B() { opcodeLd(registerE, registerE); }
void CPU::opcode5C() { opcodeLd(registerE, registerH); }
void CPU::opcode5D() { opcodeLd(registerE, registerL); }
void CPU::opcode5E() { opcodeLd(registerE, Address(registerHL)); }
void CPU::opcode5F() { opcodeLd(registerE, registerA); }
void CPU::opcode60() { opcodeLd(registerH, registerB); }
void CPU::opcode61() { opcodeLd(registerH, registerC); }
void CPU::opcode62() { opcodeLd(registerH, registerD); }
void CPU::opcode63() { opcodeLd(registerH, registerE); }
void CPU::opcode64() { opcodeLd(registerH, registerH); }
void CPU::opcode65() { opcodeLd(registerH, registerL); }
void CPU::opcode66() { opcodeLd(registerH, Address(registerHL)); }
void CPU::opcode67() { opcodeLd(registerH, registerA); }
void CPU::opcode68() { opcodeLd(registerL, registerB); }
void CPU::opcode69() { opcodeLd(registerL, registerC); }
void CPU::opcode6A() { opcodeLd(registerL, registerD); }
void CPU::opcode6B() { opcodeLd(registerL, registerE); }
void CPU::opcode6C() { opcodeLd(registerL, registerH); }
void CPU::opcode6D() { opcodeLd(registerL, registerL); }
void CPU::opcode6E() { opcodeLd(registerL, Address(registerHL)); }
void CPU::opcode6F() { opcodeLd(registerL, registerA); }
void CPU::opcode70() { opcodeLd(Address(registerHL), registerB); }
void CPU::opcode71() { opcodeLd(Address(registerHL), registerC); }
void CPU::opcode72() { opcodeLd(Address(registerHL), registerD); }
void CPU::opcode73() { opcodeLd(Address(registerHL), registerE); }
void CPU::opcode74() { opcodeLd(Address(registerHL), registerH); }
void CPU::opcode75() { opcodeLd(Address(registerHL), registerL); }
void CPU::opcode76() { opcodeHalt(); }
void CPU::opcode77() { opcodeLd(Address(registerHL), registerA); }
void CPU::opcode78() { opcodeLd(registerA, registerB); }
void CPU::opcode79() { opcodeLd(registerA, registerC); }
void CPU::opcode7A() { opcodeLd(registerA, registerD); }
void CPU::opcode7B() { opcodeLd(registerA, registerE); }
void CPU::opcode7C() { opcodeLd(registerA, registerH); }
void CPU::opcode7D() { opcodeLd(registerA, registerL); }
void CPU::opcode7E() { opcodeLd(registerA, Address(registerHL)); }
void CPU::opcode7F() { opcodeLd(registerA, registerA); }
void CPU::opcode80() { opcodeAddA(registerB); }
void CPU::opcode81() { opcodeAddA(registerC); }
void CPU::opcode82() { opcodeAddA(registerD); }
void CPU::opcode83() { opcodeAddA(registerE); }
void CPU::opcode84() { opcodeAddA(registerH); }
void CPU::opcode85() { opcodeAddA(registerL); }
void CPU::opcode86() { opcodeAddA(Address(registerHL)); }
void CPU::opcode87() { opcodeAddA(registerA); }
void CPU::opcode88() { opcodeAdc(registerB); }
void CPU::opcode89() { opcodeAdc(registerC); }
void CPU::opcode8A() { opcodeAdc(registerD); }
void CPU::opcode8B() { opcodeAdc(registerE); }
void CPU::opcode8C() { opcodeAdc(registerH); }
void CPU::opcode8D() { opcodeAdc(registerL); }
void CPU::opcode8E() { opcodeAdc(Address(registerHL)); }
void CPU::opcode8F() { opcodeAdc(registerA); }
void CPU::opcode90() { opcodeSub(registerB); }
void CPU::opcode91() { opcodeSub(registerC); }
void CPU::opcode92() { opcodeSub(registerD); }
void CPU::opcode93() { opcodeSub(registerE); }
void CPU::opcode94() { opcodeSub(registerH); }
void CPU::opcode95() { opcodeSub(registerL); }
void CPU::opcode96() { opcodeSub(Address(registerHL)); }
void CPU::opcode97() { opcodeSub(registerA); }
void CPU::opcode98() { opcodeSbc(registerB); }
void CPU::opcode99() { opcodeSbc(registerC); }
void CPU::opcode9A() { opcodeSbc(registerD); }
void CPU::opcode9B() { opcodeSbc(registerE); }
void CPU::opcode9C() { opcodeSbc(registerH); }
void CPU::opcode9D() { opcodeSbc(registerL); }
void CPU::opcode9E() { opcodeSbc(Address(registerHL)); }
void CPU::opcode9F() { opcodeSbc(registerA); }
void CPU::opcodeA0() { opcodeAnd(registerB); }
void CPU::opcodeA1() { opcodeAnd(registerC); }
void CPU::opcodeA2() { opcodeAnd(registerD); }
void CPU::opcodeA3() { opcodeAnd(registerE); }
void CPU::opcodeA4() { opcodeAnd(registerH); }
void CPU::opcodeA5() { opcodeAnd(registerL); }
void CPU::opcodeA6() { opcodeAnd(Address(registerHL)); }
void CPU::opcodeA7() { opcodeAnd(registerA); }
void CPU::opcodeA8() { opcodeXor(registerB); }
void CPU::opcodeA9() { opcodeXor(registerC); }
void CPU::opcodeAA() { opcodeXor(registerD); }
void CPU::opcodeAB() { opcodeXor(registerE); }
void CPU::opcodeAC() { opcodeXor(registerH); }
void CPU::opcodeAD() { opcodeXor(registerL); }
void CPU::opcodeAE() { opcodeXor(Address(registerHL)); }
void CPU::opcodeAF() { opcodeXor(registerA); }
void CPU::opcodeB0() { opcodeOr(registerB); }
void CPU::opcodeB1() { opcodeOr(registerC); }
void CPU::opcodeB2() { opcodeOr(registerD); }
void CPU::opcodeB3() { opcodeOr(registerE); }
void CPU::opcodeB4() { opcodeOr(registerH); }
void CPU::opcodeB5() { opcodeOr(registerL); }
void CPU::opcodeB6() { opcodeOr(Address(registerHL)); }
void CPU::opcodeB7() { opcodeOr(registerA); }
void CPU::opcodeB8() { opcodeCp(registerB); }
void CPU::opcodeB9() { opcodeCp(registerC); }
void CPU::opcodeBA() { opcodeCp(registerD); }
void CPU::opcodeBB() { opcodeCp(registerE); }
void CPU::opcodeBC() { opcodeCp(registerH); }
void CPU::opcodeBD() { opcodeCp(registerL); }
void CPU::opcodeBE() { opcodeCp(Address(registerHL)); }
void CPU::opcodeBF() { opcodeCp(registerA); }
void CPU::opcodeC0() { opcodeRet(Condition::NZ); }
void CPU::opcodeC1() { opcodePop(registerBC); }
void CPU::opcodeC2() { opcodeJp(Condition::NZ); }
void CPU::opcodeC3() { opcodeJp(); }
void CPU::opcodeC4() { opcodeCall(Condition::NZ); }
void CPU::opcodeC5() { opcodePush(registerBC); }
void CPU::opcodeC6() { opcodeAddA(); }
void CPU::opcodeC7() { opcodeRst(cpu::RST1); }
void CPU::opcodeC8() { opcodeRet(Condition::Z); }
void CPU::opcodeC9() { opcodeRet(); }
void CPU::opcodeCA() { opcodeJp(Condition::Z); }
void CPU::opcodeCB() { /* External Ops */ }
void CPU::opcodeCC() { opcodeCall(Condition::Z); }
void CPU::opcodeCD() { opcodeCall(); }
void CPU::opcodeCE() { opcodeAdc(); }
void CPU::opcodeCF() { opcodeRst(cpu::RST2); }
void CPU::opcodeD0() { opcodeRet(Condition::NC); }
void CPU::opcodeD1() { opcodePop(registerDE); }
void CPU::opcodeD2() { opcodeJp(Condition::NC); }
void CPU::opcodeD3() { /* Undefined */ }
void CPU::opcodeD4() { opcodeCall(Condition::NC); }
void CPU::opcodeD5() { opcodePush(registerDE); }
void CPU::opcodeD6() { opcodeSub(); }
void CPU::opcodeD7() { opcodeRst(cpu::RST3); }
void CPU::opcodeD8() { opcodeRet(Condition::C); }
void CPU::opcodeD9() { opcodeReti(); }
void CPU::opcodeDA() { opcodeJp(Condition::C); }
void CPU::opcodeDB() { /* Undefined */ }
void CPU::opcodeDC() { opcodeCall(Condition::C); }
void CPU::opcodeDD() { /* Undefined */ }
void CPU::opcodeDE() { opcodeSbc(); }
void CPU::opcodeDF() { opcodeRst(cpu::RST4); }
void CPU::opcodeE0() { opcodeLdhIntoData(); }
void CPU::opcodeE1() { opcodePop(registerHL); }
void CPU::opcodeE2() { opcodeLdhIntoC(); }
void CPU::opcodeE3() { /* Undefined */ }
void CPU::opcodeE4() { /* Undefined */ }
void CPU::opcodeE5() { opcodePush(registerHL); }
void CPU::opcodeE6() { opcodeAnd(); }
void CPU::opcodeE7() { opcodeRst(cpu::RST5); }
void CPU::opcodeE8() { opcodeAddSP(); }
void CPU::opcodeE9() { opcodeJp(Address(registerHL)); }
void CPU::opcodeEA() { opcodeLdToAddr(registerA); }
void CPU::opcodeEB() { /* Undefined */ }
void CPU::opcodeEC() { /* Undefined */ }
void CPU::opcodeED() { /* Undefined */ }
void CPU::opcodeEE() { opcodeXor(); }
void CPU::opcodeEF() { opcodeRst(cpu::RST6); }
void CPU::opcodeF0() { opcodeLdhIntoA(); }
void CPU::opcodeF1() { opcodePop(registerAF); }
void CPU::opcodeF2() { opcodeLdhCIntoA(); }
void CPU::opcodeF3() { opcodeDi(); }
void CPU::opcodeF4() { /* Undefined */ }
void CPU::opcodeF5() { opcodePush(registerAF); }
void CPU::opcodeF6() { opcodeOr(); }
void CPU::opcodeF7() { opcodeRst(cpu::RST7); }
void CPU::opcodeF8() { opcodeLdhl(); }
void CPU::opcodeF9() { opcodeLd(sp, registerHL); }
void CPU::opcodeFA() { opcodeLdFromAddr(registerA); }
void CPU::opcodeFB() { opcodeEi(); }
void CPU::opcodeFC() { /* Undefined */ }
void CPU::opcodeFD() { /* Undefined */ }
void CPU::opcodeFE() { opcodeCp(); }
void CPU::opcodeFF() { opcodeRst(cpu::RST8); }

/**
 * This section contains two-byte opcodes, which are triggered when prefixed with
 * the CB instruction above.
 */

void CPU::opcodeCB00() { opcodeRlc(registerB); }
void CPU::opcodeCB01() { opcodeRlc(registerC); }
void CPU::opcodeCB02() { opcodeRlc(registerD); }
void CPU::opcodeCB03() { opcodeRlc(registerE); }
void CPU::opcodeCB04() { opcodeRlc(registerH); }
void CPU::opcodeCB05() { opcodeRlc(registerL); }
void CPU::opcodeCB06() { opcodeRlc(Address(registerHL)); }
void CPU::opcodeCB07() { opcodeRlc(registerA); }
void CPU::opcodeCB08() { opcodeRrc(registerB); }
void CPU::opcodeCB09() { opcodeRrc(registerC); }
void CPU::opcodeCB0A() { opcodeRrc(registerD); }
void CPU::opcodeCB0B() { opcodeRrc(registerE); }
void CPU::opcodeCB0C() { opcodeRrc(registerH); }
void CPU::opcodeCB0D() { opcodeRrc(registerL); }
void CPU::opcodeCB0E() { opcodeRrc(Address(registerHL)); }
void CPU::opcodeCB0F() { opcodeRrc(registerA); }
void CPU::opcodeCB10() { opcodeRl(registerB); }
void CPU::opcodeCB11() { opcodeRl(registerC); }
void CPU::opcodeCB12() { opcodeRl(registerD); }
void CPU::opcodeCB13() { opcodeRl(registerE); }
void CPU::opcodeCB14() { opcodeRl(registerH); }
void CPU::opcodeCB15() { opcodeRl(registerL); }
void CPU::opcodeCB16() { opcodeRl(Address(registerHL)); }
void CPU::opcodeCB17() { opcodeRl(registerA); }
void CPU::opcodeCB18() { opcodeRr(registerB); }
void CPU::opcodeCB19() { opcodeRr(registerC); }
void CPU::opcodeCB1A() { opcodeRr(registerD); }
void CPU::opcodeCB1B() { opcodeRr(registerE); }
void CPU::opcodeCB1C() { opcodeRr(registerH); }
void CPU::opcodeCB1D() { opcodeRr(registerL); }
void CPU::opcodeCB1E() { opcodeRr(Address(registerHL)); }
void CPU::opcodeCB1F() { opcodeRr(registerA); }
void CPU::opcodeCB20() { opcodeSla(registerB); }
void CPU::opcodeCB21() { opcodeSla(registerC); }
void CPU::opcodeCB22() { opcodeSla(registerD); }
void CPU::opcodeCB23() { opcodeSla(registerE); }
void CPU::opcodeCB24() { opcodeSla(registerH); }
void CPU::opcodeCB25() { opcodeSla(registerL); }
void CPU::opcodeCB26() { opcodeSla(Address(registerHL)); }
void CPU::opcodeCB27() { opcodeSla(registerA); }
void CPU::opcodeCB28() { opcodeSra(registerB); }
void CPU::opcodeCB29() { opcodeSra(registerC); }
void CPU::opcodeCB2A() { opcodeSra(registerD); }
void CPU::opcodeCB2B() { opcodeSra(registerE); }
void CPU::opcodeCB2C() { opcodeSra(registerH); }
void CPU::opcodeCB2D() { opcodeSra(registerL); }
void CPU::opcodeCB2E() { opcodeSra(Address(registerHL)); }
void CPU::opcodeCB2F() { opcodeSra(registerA); }
void CPU::opcodeCB30() { opcodeSwap(registerB); }
void CPU::opcodeCB31() { opcodeSwap(registerC); }
void CPU::opcodeCB32() { opcodeSwap(registerD); }
void CPU::opcodeCB33() { opcodeSwap(registerE); }
void CPU::opcodeCB34() { opcodeSwap(registerH); }
void CPU::opcodeCB35() { opcodeSwap(registerL); }
void CPU::opcodeCB36() { opcodeSwap(Address(registerHL)); }
void CPU::opcodeCB37() { opcodeSwap(registerA); }
void CPU::opcodeCB38() { opcodeSrl(registerB); }
void CPU::opcodeCB39() { opcodeSrl(registerC); }
void CPU::opcodeCB3A() { opcodeSrl(registerD); }
void CPU::opcodeCB3B() { opcodeSrl(registerE); }
void CPU::opcodeCB3C() { opcodeSrl(registerH); }
void CPU::opcodeCB3D() { opcodeSrl(registerL); }
void CPU::opcodeCB3E() { opcodeSrl(Address(registerHL)); }
void CPU::opcodeCB3F() { opcodeSrl(registerA); }
void CPU::opcodeCB40() { opcodeBit(0, registerB); }
void CPU::opcodeCB41() { opcodeBit(0, registerC); }
void CPU::opcodeCB42() { opcodeBit(0, registerD); }
void CPU::opcodeCB43() { opcodeBit(0, registerE); }
void CPU::opcodeCB44() { opcodeBit(0, registerH); }
void CPU::opcodeCB45() { opcodeBit(0, registerL); }
void CPU::opcodeCB46() { opcodeBit(0, Address(registerHL)); }
void CPU::opcodeCB47() { opcodeBit(0, registerA); }
void CPU::opcodeCB48() { opcodeBit(1, registerB); }
void CPU::opcodeCB49() { opcodeBit(1, registerC); }
void CPU::opcodeCB4A() { opcodeBit(1, registerD); }
void CPU::opcodeCB4B() { opcodeBit(1, registerE); }
void CPU::opcodeCB4C() { opcodeBit(1, registerH); }
void CPU::opcodeCB4D() { opcodeBit(1, registerL); }
void CPU::opcodeCB4E() { opcodeBit(1, Address(registerHL)); }
void CPU::opcodeCB4F() { opcodeBit(1, registerA); }
void CPU::opcodeCB50() { opcodeBit(2, registerB); }
void CPU::opcodeCB51() { opcodeBit(2, registerC); }
void CPU::opcodeCB52() { opcodeBit(2, registerD); }
void CPU::opcodeCB53() { opcodeBit(2, registerE); }
void CPU::opcodeCB54() { opcodeBit(2, registerH); }
void CPU::opcodeCB55() { opcodeBit(2, registerL); }
void CPU::opcodeCB56() { opcodeBit(2, Address(registerHL)); }
void CPU::opcodeCB57() { opcodeBit(2, registerA); }
void CPU::opcodeCB58() { opcodeBit(3, registerB); }
void CPU::opcodeCB59() { opcodeBit(3, registerC); }
void CPU::opcodeCB5A() { opcodeBit(3, registerD); }
void CPU::opcodeCB5B() { opcodeBit(3, registerE); }
void CPU::opcodeCB5C() { opcodeBit(3, registerH); }
void CPU::opcodeCB5D() { opcodeBit(3, registerL); }
void CPU::opcodeCB5E() { opcodeBit(3, Address(registerHL)); }
void CPU::opcodeCB5F() { opcodeBit(3, registerA); }
void CPU::opcodeCB60() { opcodeBit(4, registerB); }
void CPU::opcodeCB61() { opcodeBit(4, registerC); }
void CPU::opcodeCB62() { opcodeBit(4, registerD); }
void CPU::opcodeCB63() { opcodeBit(4, registerE); }
void CPU::opcodeCB64() { opcodeBit(4, registerH); }
void CPU::opcodeCB65() { opcodeBit(4, registerL); }
void CPU::opcodeCB66() { opcodeBit(4, Address(registerHL)); }
void CPU::opcodeCB67() { opcodeBit(4, registerA); }
void CPU::opcodeCB68() { opcodeBit(5, registerB); }
void CPU::opcodeCB69() { opcodeBit(5, registerC); }
void CPU::opcodeCB6A() { opcodeBit(5, registerD); }
void CPU::opcodeCB6B() { opcodeBit(5, registerE); }
void CPU::opcodeCB6C() { opcodeBit(5, registerH); }
void CPU::opcodeCB6D() { opcodeBit(5, registerL); }
void CPU::opcodeCB6E() { opcodeBit(5, Address(registerHL)); }
void CPU::opcodeCB6F() { opcodeBit(5, registerA); }
void CPU::opcodeCB70() { opcodeBit(6, registerB); }
void CPU::opcodeCB71() { opcodeBit(6, registerC); }
void CPU::opcodeCB72() { opcodeBit(6, registerD); }
void CPU::opcodeCB73() { opcodeBit(6, registerE); }
void CPU::opcodeCB74() { opcodeBit(6, registerH); }
void CPU::opcodeCB75() { opcodeBit(6, registerL); }
void CPU::opcodeCB76() { opcodeBit(6, Address(registerHL)); }
void CPU::opcodeCB77() { opcodeBit(6, registerA); }
void CPU::opcodeCB78() { opcodeBit(7, registerB); }
void CPU::opcodeCB79() { opcodeBit(7, registerC); }
void CPU::opcodeCB7A() { opcodeBit(7, registerD); }
void CPU::opcodeCB7B() { opcodeBit(7, registerE); }
void CPU::opcodeCB7C() { opcodeBit(7, registerH); }
void CPU::opcodeCB7D() { opcodeBit(7, registerL); }
void CPU::opcodeCB7E() { opcodeBit(7, Address(registerHL)); }
void CPU::opcodeCB7F() { opcodeBit(7, registerA); }
void CPU::opcodeCB80() { opcodeRes(0, registerB); }
void CPU::opcodeCB81() { opcodeRes(0, registerC); }
void CPU::opcodeCB82() { opcodeRes(0, registerD); }
void CPU::opcodeCB83() { opcodeRes(0, registerE); }
void CPU::opcodeCB84() { opcodeRes(0, registerH); }
void CPU::opcodeCB85() { opcodeRes(0, registerL); }
void CPU::opcodeCB86() { opcodeRes(0, Address(registerHL)); }
void CPU::opcodeCB87() { opcodeRes(0, registerA); }
void CPU::opcodeCB88() { opcodeRes(1, registerB); }
void CPU::opcodeCB89() { opcodeRes(1, registerC); }
void CPU::opcodeCB8A() { opcodeRes(1, registerD); }
void CPU::opcodeCB8B() { opcodeRes(1, registerE); }
void CPU::opcodeCB8C() { opcodeRes(1, registerH); }
void CPU::opcodeCB8D() { opcodeRes(1, registerL); }
void CPU::opcodeCB8E() { opcodeRes(1, Address(registerHL)); }
void CPU::opcodeCB8F() { opcodeRes(1, registerA); }
void CPU::opcodeCB90() { opcodeRes(2, registerB); }
void CPU::opcodeCB91() { opcodeRes(2, registerC); }
void CPU::opcodeCB92() { opcodeRes(2, registerD); }
void CPU::opcodeCB93() { opcodeRes(2, registerE); }
void CPU::opcodeCB94() { opcodeRes(2, registerH); }
void CPU::opcodeCB95() { opcodeRes(2, registerL); }
void CPU::opcodeCB96() { opcodeRes(2, Address(registerHL)); }
void CPU::opcodeCB97() { opcodeRes(2, registerA); }
void CPU::opcodeCB98() { opcodeRes(3, registerB); }
void CPU::opcodeCB99() { opcodeRes(3, registerC); }
void CPU::opcodeCB9A() { opcodeRes(3, registerD); }
void CPU::opcodeCB9B() { opcodeRes(3, registerE); }
void CPU::opcodeCB9C() { opcodeRes(3, registerH); }
void CPU::opcodeCB9D() { opcodeRes(3, registerL); }
void CPU::opcodeCB9E() { opcodeRes(3, Address(registerHL)); }
void CPU::opcodeCB9F() { opcodeRes(3, registerA); }
void CPU::opcodeCBA0() { opcodeRes(4, registerB); }
void CPU::opcodeCBA1() { opcodeRes(4, registerC); }
void CPU::opcodeCBA2() { opcodeRes(4, registerD); }
void CPU::opcodeCBA3() { opcodeRes(4, registerE); }
void CPU::opcodeCBA4() { opcodeRes(4, registerH); }
void CPU::opcodeCBA5() { opcodeRes(4, registerL); }
void CPU::opcodeCBA6() { opcodeRes(4, Address(registerHL)); }
void CPU::opcodeCBA7() { opcodeRes(4, registerA); }
void CPU::opcodeCBA8() { opcodeRes(5, registerB); }
void CPU::opcodeCBA9() { opcodeRes(5, registerC); }
void CPU::opcodeCBAA() { opcodeRes(5, registerD); }
void CPU::opcodeCBAB() { opcodeRes(5, registerE); }
void CPU::opcodeCBAC() { opcodeRes(5, registerH); }
void CPU::opcodeCBAD() { opcodeRes(5, registerL); }
void CPU::opcodeCBAE() { opcodeRes(5, Address(registerHL)); }
void CPU::opcodeCBAF() { opcodeRes(5, registerA); }
void CPU::opcodeCBB0() { opcodeRes(6, registerB); }
void CPU::opcodeCBB1() { opcodeRes(6, registerC); }
void CPU::opcodeCBB2() { opcodeRes(6, registerD); }
void CPU::opcodeCBB3() { opcodeRes(6, registerE); }
void CPU::opcodeCBB4() { opcodeRes(6, registerH); }
void CPU::opcodeCBB5() { opcodeRes(6, registerL); }
void CPU::opcodeCBB6() { opcodeRes(6, Address(registerHL)); }
void CPU::opcodeCBB7() { opcodeRes(6, registerA); }
void CPU::opcodeCBB8() { opcodeRes(7, registerB); }
void CPU::opcodeCBB9() { opcodeRes(7, registerC); }
void CPU::opcodeCBBA() { opcodeRes(7, registerD); }
void CPU::opcodeCBBB() { opcodeRes(7, registerE); }
void CPU::opcodeCBBC() { opcodeRes(7, registerH); }
void CPU::opcodeCBBD() { opcodeRes(7, registerL); }
void CPU::opcodeCBBE() { opcodeRes(7, Address(registerHL)); }
void CPU::opcodeCBBF() { opcodeRes(7, registerA); }
void CPU::opcodeCBC0() { opcodeSet(0, registerB); }
void CPU::opcodeCBC1() { opcodeSet(0, registerC); }
void CPU::opcodeCBC2() { opcodeSet(0, registerD); }
void CPU::opcodeCBC3() { opcodeSet(0, registerE); }
void CPU::opcodeCBC4() { opcodeSet(0, registerH); }
void CPU::opcodeCBC5() { opcodeSet(0, registerL); }
void CPU::opcodeCBC6() { opcodeSet(0, Address(registerHL)); }
void CPU::opcodeCBC7() { opcodeSet(0, registerA); }
void CPU::opcodeCBC8() { opcodeSet(1, registerB); }
void CPU::opcodeCBC9() { opcodeSet(1, registerC); }
void CPU::opcodeCBCA() { opcodeSet(1, registerD); }
void CPU::opcodeCBCB() { opcodeSet(1, registerE); }
void CPU::opcodeCBCC() { opcodeSet(1, registerH); }
void CPU::opcodeCBCD() { opcodeSet(1, registerL); }
void CPU::opcodeCBCE() { opcodeSet(1, Address(registerHL)); }
void CPU::opcodeCBCF() { opcodeSet(1, registerA); }
void CPU::opcodeCBD0() { opcodeSet(2, registerB); }
void CPU::opcodeCBD1() { opcodeSet(2, registerC); }
void CPU::opcodeCBD2() { opcodeSet(2, registerD); }
void CPU::opcodeCBD3() { opcodeSet(2, registerE); }
void CPU::opcodeCBD4() { opcodeSet(2, registerH); }
void CPU::opcodeCBD5() { opcodeSet(2, registerL); }
void CPU::opcodeCBD6() { opcodeSet(2, Address(registerHL)); }
void CPU::opcodeCBD7() { opcodeSet(2, registerA); }
void CPU::opcodeCBD8() { opcodeSet(3, registerB); }
void CPU::opcodeCBD9() { opcodeSet(3, registerC); }
void CPU::opcodeCBDA() { opcodeSet(3, registerD); }
void CPU::opcodeCBDB() { opcodeSet(3, registerE); }
void CPU::opcodeCBDC() { opcodeSet(3, registerH); }
void CPU::opcodeCBDD() { opcodeSet(3, registerL); }
void CPU::opcodeCBDE() { opcodeSet(3, Address(registerHL)); }
void CPU::opcodeCBDF() { opcodeSet(3, registerA); }
void CPU::opcodeCBE0() { opcodeSet(4, registerB); }
void CPU::opcodeCBE1() { opcodeSet(4, registerC); }
void CPU::opcodeCBE2() { opcodeSet(4, registerD); }
void CPU::opcodeCBE3() { opcodeSet(4, registerE); }
void CPU::opcodeCBE4() { opcodeSet(4, registerH); }
void CPU::opcodeCBE5() { opcodeSet(4, registerL); }
void CPU::opcodeCBE6() { opcodeSet(4, Address(registerHL)); }
void CPU::opcodeCBE7() { opcodeSet(4, registerA); }
void CPU::opcodeCBE8() { opcodeSet(5, registerB); }
void CPU::opcodeCBE9() { opcodeSet(5, registerC); }
void CPU::opcodeCBEA() { opcodeSet(5, registerD); }
void CPU::opcodeCBEB() { opcodeSet(5, registerE); }
void CPU::opcodeCBEC() { opcodeSet(5, registerH); }
void CPU::opcodeCBED() { opcodeSet(5, registerL); }
void CPU::opcodeCBEE() { opcodeSet(5, Address(registerHL)); }
void CPU::opcodeCBEF() { opcodeSet(5, registerA); }
void CPU::opcodeCBF0() { opcodeSet(6, registerB); }
void CPU::opcodeCBF1() { opcodeSet(6, registerC); }
void CPU::opcodeCBF2() { opcodeSet(6, registerD); }
void CPU::opcodeCBF3() { opcodeSet(6, registerE); }
void CPU::opcodeCBF4() { opcodeSet(6, registerH); }
void CPU::opcodeCBF5() { opcodeSet(6, registerL); }
void CPU::opcodeCBF6() { opcodeSet(6, Address(registerHL)); }
void CPU::opcodeCBF7() { opcodeSet(6, registerA); }
void CPU::opcodeCBF8() { opcodeSet(7, registerB); }
void CPU::opcodeCBF9() { opcodeSet(7, registerC); }
void CPU::opcodeCBFA() { opcodeSet(7, registerD); }
void CPU::opcodeCBFB() { opcodeSet(7, registerE); }
void CPU::opcodeCBFC() { opcodeSet(7, registerH); }
void CPU::opcodeCBFD() { opcodeSet(7, registerL); }
void CPU::opcodeCBFE() { opcodeSet(7, Address(registerHL)); }
void CPU::opcodeCBFF() { opcodeSet(7, registerA); }
