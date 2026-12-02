//! 256개 opcode의 상수, 이름, 피연산자 형식. 형식 비트와 셋째 피연산자는 MMIXware `mmix-sim.w`의 `info` 표와 같다.

use super::special::{RD, RE, RJ, RM};

/// Z가 즉치값
pub const Z_IMMED: u8 = 0x01;
/// $Z가 입력
pub const Z_SOURCE: u8 = 0x02;
/// Y가 즉치값
pub const Y_IMMED: u8 = 0x04;
/// $Y가 입력
pub const Y_SOURCE: u8 = 0x08;
/// $X가 입력(b)
pub const X_SOURCE: u8 = 0x10;
/// $X가 결과
pub const X_DEST: u8 = 0x20;
/// YZ(또는 XYZ)가 상대 주소
pub const REL_ADDR: u8 = 0x40;
/// 레지스터 스택을 움직이는 명령(PUSH·POP·UNSAVE)
pub const PUSH_POP: u8 = 0x80;

/// 셋째 피연산자가 없음(rB는 셋째 피연산자로 쓰이지 않는다)
pub const NO_THIRD: u8 = 0;

#[derive(Clone, Copy, Debug)]
pub struct OpInfo {
    pub name: &'static str,
    pub flags: u8,
    /// b에 넣을 특수 레지스터(또는 TRAP·TRIP의 $255) 번호. `NO_THIRD`면 없다
    pub third: u8,
}

macro_rules! opcodes {
    ($($ident:ident = $code:literal $name:literal $flags:literal $third:expr;)*) => {
        $(pub const $ident: u8 = $code;)*
        pub static INFO: [OpInfo; 256] = {
            let mut t = [OpInfo { name: "", flags: 0, third: NO_THIRD }; 256];
            $(t[$code] = OpInfo { name: $name, flags: $flags, third: $third as u8 };)*
            t
        };
    };
}

opcodes! {
    TRAP = 0x00 "TRAP" 0x0a 255;
    FCMP = 0x01 "FCMP" 0x2a NO_THIRD;
    FUN = 0x02 "FUN" 0x2a NO_THIRD;
    FEQL = 0x03 "FEQL" 0x2a NO_THIRD;
    FADD = 0x04 "FADD" 0x2a NO_THIRD;
    FIX = 0x05 "FIX" 0x26 NO_THIRD;
    FSUB = 0x06 "FSUB" 0x2a NO_THIRD;
    FIXU = 0x07 "FIXU" 0x26 NO_THIRD;
    FLOT = 0x08 "FLOT" 0x26 NO_THIRD;
    FLOTI = 0x09 "FLOTI" 0x25 NO_THIRD;
    FLOTU = 0x0a "FLOTU" 0x26 NO_THIRD;
    FLOTUI = 0x0b "FLOTUI" 0x25 NO_THIRD;
    SFLOT = 0x0c "SFLOT" 0x26 NO_THIRD;
    SFLOTI = 0x0d "SFLOTI" 0x25 NO_THIRD;
    SFLOTU = 0x0e "SFLOTU" 0x26 NO_THIRD;
    SFLOTUI = 0x0f "SFLOTUI" 0x25 NO_THIRD;
    FMUL = 0x10 "FMUL" 0x2a NO_THIRD;
    FCMPE = 0x11 "FCMPE" 0x2a RE;
    FUNE = 0x12 "FUNE" 0x2a RE;
    FEQLE = 0x13 "FEQLE" 0x2a RE;
    FDIV = 0x14 "FDIV" 0x2a NO_THIRD;
    FSQRT = 0x15 "FSQRT" 0x26 NO_THIRD;
    FREM = 0x16 "FREM" 0x2a NO_THIRD;
    FINT = 0x17 "FINT" 0x26 NO_THIRD;
    MUL = 0x18 "MUL" 0x2a NO_THIRD;
    MULI = 0x19 "MULI" 0x29 NO_THIRD;
    MULU = 0x1a "MULU" 0x2a NO_THIRD;
    MULUI = 0x1b "MULUI" 0x29 NO_THIRD;
    DIV = 0x1c "DIV" 0x2a NO_THIRD;
    DIVI = 0x1d "DIVI" 0x29 NO_THIRD;
    DIVU = 0x1e "DIVU" 0x2a RD;
    DIVUI = 0x1f "DIVUI" 0x29 RD;
    ADD = 0x20 "ADD" 0x2a NO_THIRD;
    ADDI = 0x21 "ADDI" 0x29 NO_THIRD;
    ADDU = 0x22 "ADDU" 0x2a NO_THIRD;
    ADDUI = 0x23 "ADDUI" 0x29 NO_THIRD;
    SUB = 0x24 "SUB" 0x2a NO_THIRD;
    SUBI = 0x25 "SUBI" 0x29 NO_THIRD;
    SUBU = 0x26 "SUBU" 0x2a NO_THIRD;
    SUBUI = 0x27 "SUBUI" 0x29 NO_THIRD;
    IIADDU = 0x28 "2ADDU" 0x2a NO_THIRD;
    IIADDUI = 0x29 "2ADDUI" 0x29 NO_THIRD;
    IVADDU = 0x2a "4ADDU" 0x2a NO_THIRD;
    IVADDUI = 0x2b "4ADDUI" 0x29 NO_THIRD;
    VIIIADDU = 0x2c "8ADDU" 0x2a NO_THIRD;
    VIIIADDUI = 0x2d "8ADDUI" 0x29 NO_THIRD;
    XVIADDU = 0x2e "16ADDU" 0x2a NO_THIRD;
    XVIADDUI = 0x2f "16ADDUI" 0x29 NO_THIRD;
    CMP = 0x30 "CMP" 0x2a NO_THIRD;
    CMPI = 0x31 "CMPI" 0x29 NO_THIRD;
    CMPU = 0x32 "CMPU" 0x2a NO_THIRD;
    CMPUI = 0x33 "CMPUI" 0x29 NO_THIRD;
    NEG = 0x34 "NEG" 0x26 NO_THIRD;
    NEGI = 0x35 "NEGI" 0x25 NO_THIRD;
    NEGU = 0x36 "NEGU" 0x26 NO_THIRD;
    NEGUI = 0x37 "NEGUI" 0x25 NO_THIRD;
    SL = 0x38 "SL" 0x2a NO_THIRD;
    SLI = 0x39 "SLI" 0x29 NO_THIRD;
    SLU = 0x3a "SLU" 0x2a NO_THIRD;
    SLUI = 0x3b "SLUI" 0x29 NO_THIRD;
    SR = 0x3c "SR" 0x2a NO_THIRD;
    SRI = 0x3d "SRI" 0x29 NO_THIRD;
    SRU = 0x3e "SRU" 0x2a NO_THIRD;
    SRUI = 0x3f "SRUI" 0x29 NO_THIRD;

    BN = 0x40 "BN" 0x50 NO_THIRD;
    BNB = 0x41 "BNB" 0x50 NO_THIRD;
    BZ = 0x42 "BZ" 0x50 NO_THIRD;
    BZB = 0x43 "BZB" 0x50 NO_THIRD;
    BP = 0x44 "BP" 0x50 NO_THIRD;
    BPB = 0x45 "BPB" 0x50 NO_THIRD;
    BOD = 0x46 "BOD" 0x50 NO_THIRD;
    BODB = 0x47 "BODB" 0x50 NO_THIRD;
    BNN = 0x48 "BNN" 0x50 NO_THIRD;
    BNNB = 0x49 "BNNB" 0x50 NO_THIRD;
    BNZ = 0x4a "BNZ" 0x50 NO_THIRD;
    BNZB = 0x4b "BNZB" 0x50 NO_THIRD;
    BNP = 0x4c "BNP" 0x50 NO_THIRD;
    BNPB = 0x4d "BNPB" 0x50 NO_THIRD;
    BEV = 0x4e "BEV" 0x50 NO_THIRD;
    BEVB = 0x4f "BEVB" 0x50 NO_THIRD;
    PBN = 0x50 "PBN" 0x50 NO_THIRD;
    PBNB = 0x51 "PBNB" 0x50 NO_THIRD;
    PBZ = 0x52 "PBZ" 0x50 NO_THIRD;
    PBZB = 0x53 "PBZB" 0x50 NO_THIRD;
    PBP = 0x54 "PBP" 0x50 NO_THIRD;
    PBPB = 0x55 "PBPB" 0x50 NO_THIRD;
    PBOD = 0x56 "PBOD" 0x50 NO_THIRD;
    PBODB = 0x57 "PBODB" 0x50 NO_THIRD;
    PBNN = 0x58 "PBNN" 0x50 NO_THIRD;
    PBNNB = 0x59 "PBNNB" 0x50 NO_THIRD;
    PBNZ = 0x5a "PBNZ" 0x50 NO_THIRD;
    PBNZB = 0x5b "PBNZB" 0x50 NO_THIRD;
    PBNP = 0x5c "PBNP" 0x50 NO_THIRD;
    PBNPB = 0x5d "PBNPB" 0x50 NO_THIRD;
    PBEV = 0x5e "PBEV" 0x50 NO_THIRD;
    PBEVB = 0x5f "PBEVB" 0x50 NO_THIRD;
    CSN = 0x60 "CSN" 0x3a NO_THIRD;
    CSNI = 0x61 "CSNI" 0x39 NO_THIRD;
    CSZ = 0x62 "CSZ" 0x3a NO_THIRD;
    CSZI = 0x63 "CSZI" 0x39 NO_THIRD;
    CSP = 0x64 "CSP" 0x3a NO_THIRD;
    CSPI = 0x65 "CSPI" 0x39 NO_THIRD;
    CSOD = 0x66 "CSOD" 0x3a NO_THIRD;
    CSODI = 0x67 "CSODI" 0x39 NO_THIRD;
    CSNN = 0x68 "CSNN" 0x3a NO_THIRD;
    CSNNI = 0x69 "CSNNI" 0x39 NO_THIRD;
    CSNZ = 0x6a "CSNZ" 0x3a NO_THIRD;
    CSNZI = 0x6b "CSNZI" 0x39 NO_THIRD;
    CSNP = 0x6c "CSNP" 0x3a NO_THIRD;
    CSNPI = 0x6d "CSNPI" 0x39 NO_THIRD;
    CSEV = 0x6e "CSEV" 0x3a NO_THIRD;
    CSEVI = 0x6f "CSEVI" 0x39 NO_THIRD;
    ZSN = 0x70 "ZSN" 0x2a NO_THIRD;
    ZSNI = 0x71 "ZSNI" 0x29 NO_THIRD;
    ZSZ = 0x72 "ZSZ" 0x2a NO_THIRD;
    ZSZI = 0x73 "ZSZI" 0x29 NO_THIRD;
    ZSP = 0x74 "ZSP" 0x2a NO_THIRD;
    ZSPI = 0x75 "ZSPI" 0x29 NO_THIRD;
    ZSOD = 0x76 "ZSOD" 0x2a NO_THIRD;
    ZSODI = 0x77 "ZSODI" 0x29 NO_THIRD;
    ZSNN = 0x78 "ZSNN" 0x2a NO_THIRD;
    ZSNNI = 0x79 "ZSNNI" 0x29 NO_THIRD;
    ZSNZ = 0x7a "ZSNZ" 0x2a NO_THIRD;
    ZSNZI = 0x7b "ZSNZI" 0x29 NO_THIRD;
    ZSNP = 0x7c "ZSNP" 0x2a NO_THIRD;
    ZSNPI = 0x7d "ZSNPI" 0x29 NO_THIRD;
    ZSEV = 0x7e "ZSEV" 0x2a NO_THIRD;
    ZSEVI = 0x7f "ZSEVI" 0x29 NO_THIRD;

    LDB = 0x80 "LDB" 0x2a NO_THIRD;
    LDBI = 0x81 "LDBI" 0x29 NO_THIRD;
    LDBU = 0x82 "LDBU" 0x2a NO_THIRD;
    LDBUI = 0x83 "LDBUI" 0x29 NO_THIRD;
    LDW = 0x84 "LDW" 0x2a NO_THIRD;
    LDWI = 0x85 "LDWI" 0x29 NO_THIRD;
    LDWU = 0x86 "LDWU" 0x2a NO_THIRD;
    LDWUI = 0x87 "LDWUI" 0x29 NO_THIRD;
    LDT = 0x88 "LDT" 0x2a NO_THIRD;
    LDTI = 0x89 "LDTI" 0x29 NO_THIRD;
    LDTU = 0x8a "LDTU" 0x2a NO_THIRD;
    LDTUI = 0x8b "LDTUI" 0x29 NO_THIRD;
    LDO = 0x8c "LDO" 0x2a NO_THIRD;
    LDOI = 0x8d "LDOI" 0x29 NO_THIRD;
    LDOU = 0x8e "LDOU" 0x2a NO_THIRD;
    LDOUI = 0x8f "LDOUI" 0x29 NO_THIRD;
    LDSF = 0x90 "LDSF" 0x2a NO_THIRD;
    LDSFI = 0x91 "LDSFI" 0x29 NO_THIRD;
    LDHT = 0x92 "LDHT" 0x2a NO_THIRD;
    LDHTI = 0x93 "LDHTI" 0x29 NO_THIRD;
    CSWAP = 0x94 "CSWAP" 0x3a NO_THIRD;
    CSWAPI = 0x95 "CSWAPI" 0x39 NO_THIRD;
    LDUNC = 0x96 "LDUNC" 0x2a NO_THIRD;
    LDUNCI = 0x97 "LDUNCI" 0x29 NO_THIRD;
    LDVTS = 0x98 "LDVTS" 0x2a NO_THIRD;
    LDVTSI = 0x99 "LDVTSI" 0x29 NO_THIRD;
    PRELD = 0x9a "PRELD" 0x0a NO_THIRD;
    PRELDI = 0x9b "PRELDI" 0x09 NO_THIRD;
    PREGO = 0x9c "PREGO" 0x0a NO_THIRD;
    PREGOI = 0x9d "PREGOI" 0x09 NO_THIRD;
    GO = 0x9e "GO" 0x2a NO_THIRD;
    GOI = 0x9f "GOI" 0x29 NO_THIRD;
    STB = 0xa0 "STB" 0x1a NO_THIRD;
    STBI = 0xa1 "STBI" 0x19 NO_THIRD;
    STBU = 0xa2 "STBU" 0x1a NO_THIRD;
    STBUI = 0xa3 "STBUI" 0x19 NO_THIRD;
    STW = 0xa4 "STW" 0x1a NO_THIRD;
    STWI = 0xa5 "STWI" 0x19 NO_THIRD;
    STWU = 0xa6 "STWU" 0x1a NO_THIRD;
    STWUI = 0xa7 "STWUI" 0x19 NO_THIRD;
    STT = 0xa8 "STT" 0x1a NO_THIRD;
    STTI = 0xa9 "STTI" 0x19 NO_THIRD;
    STTU = 0xaa "STTU" 0x1a NO_THIRD;
    STTUI = 0xab "STTUI" 0x19 NO_THIRD;
    STO = 0xac "STO" 0x1a NO_THIRD;
    STOI = 0xad "STOI" 0x19 NO_THIRD;
    STOU = 0xae "STOU" 0x1a NO_THIRD;
    STOUI = 0xaf "STOUI" 0x19 NO_THIRD;
    STSF = 0xb0 "STSF" 0x1a NO_THIRD;
    STSFI = 0xb1 "STSFI" 0x19 NO_THIRD;
    STHT = 0xb2 "STHT" 0x1a NO_THIRD;
    STHTI = 0xb3 "STHTI" 0x19 NO_THIRD;
    STCO = 0xb4 "STCO" 0x0a NO_THIRD;
    STCOI = 0xb5 "STCOI" 0x09 NO_THIRD;
    STUNC = 0xb6 "STUNC" 0x1a NO_THIRD;
    STUNCI = 0xb7 "STUNCI" 0x19 NO_THIRD;
    SYNCD = 0xb8 "SYNCD" 0x0a NO_THIRD;
    SYNCDI = 0xb9 "SYNCDI" 0x09 NO_THIRD;
    PREST = 0xba "PREST" 0x0a NO_THIRD;
    PRESTI = 0xbb "PRESTI" 0x09 NO_THIRD;
    SYNCID = 0xbc "SYNCID" 0x0a NO_THIRD;
    SYNCIDI = 0xbd "SYNCIDI" 0x09 NO_THIRD;
    PUSHGO = 0xbe "PUSHGO" 0xaa NO_THIRD;
    PUSHGOI = 0xbf "PUSHGOI" 0xa9 NO_THIRD;

    OR = 0xc0 "OR" 0x2a NO_THIRD;
    ORI = 0xc1 "ORI" 0x29 NO_THIRD;
    ORN = 0xc2 "ORN" 0x2a NO_THIRD;
    ORNI = 0xc3 "ORNI" 0x29 NO_THIRD;
    NOR = 0xc4 "NOR" 0x2a NO_THIRD;
    NORI = 0xc5 "NORI" 0x29 NO_THIRD;
    XOR = 0xc6 "XOR" 0x2a NO_THIRD;
    XORI = 0xc7 "XORI" 0x29 NO_THIRD;
    AND = 0xc8 "AND" 0x2a NO_THIRD;
    ANDI = 0xc9 "ANDI" 0x29 NO_THIRD;
    ANDN = 0xca "ANDN" 0x2a NO_THIRD;
    ANDNI = 0xcb "ANDNI" 0x29 NO_THIRD;
    NAND = 0xcc "NAND" 0x2a NO_THIRD;
    NANDI = 0xcd "NANDI" 0x29 NO_THIRD;
    NXOR = 0xce "NXOR" 0x2a NO_THIRD;
    NXORI = 0xcf "NXORI" 0x29 NO_THIRD;
    BDIF = 0xd0 "BDIF" 0x2a NO_THIRD;
    BDIFI = 0xd1 "BDIFI" 0x29 NO_THIRD;
    WDIF = 0xd2 "WDIF" 0x2a NO_THIRD;
    WDIFI = 0xd3 "WDIFI" 0x29 NO_THIRD;
    TDIF = 0xd4 "TDIF" 0x2a NO_THIRD;
    TDIFI = 0xd5 "TDIFI" 0x29 NO_THIRD;
    ODIF = 0xd6 "ODIF" 0x2a NO_THIRD;
    ODIFI = 0xd7 "ODIFI" 0x29 NO_THIRD;
    MUX = 0xd8 "MUX" 0x2a RM;
    MUXI = 0xd9 "MUXI" 0x29 RM;
    SADD = 0xda "SADD" 0x2a NO_THIRD;
    SADDI = 0xdb "SADDI" 0x29 NO_THIRD;
    MOR = 0xdc "MOR" 0x2a NO_THIRD;
    MORI = 0xdd "MORI" 0x29 NO_THIRD;
    MXOR = 0xde "MXOR" 0x2a NO_THIRD;
    MXORI = 0xdf "MXORI" 0x29 NO_THIRD;
    SETH = 0xe0 "SETH" 0x20 NO_THIRD;
    SETMH = 0xe1 "SETMH" 0x20 NO_THIRD;
    SETML = 0xe2 "SETML" 0x20 NO_THIRD;
    SETL = 0xe3 "SETL" 0x20 NO_THIRD;
    INCH = 0xe4 "INCH" 0x30 NO_THIRD;
    INCMH = 0xe5 "INCMH" 0x30 NO_THIRD;
    INCML = 0xe6 "INCML" 0x30 NO_THIRD;
    INCL = 0xe7 "INCL" 0x30 NO_THIRD;
    ORH = 0xe8 "ORH" 0x30 NO_THIRD;
    ORMH = 0xe9 "ORMH" 0x30 NO_THIRD;
    ORML = 0xea "ORML" 0x30 NO_THIRD;
    ORL = 0xeb "ORL" 0x30 NO_THIRD;
    ANDNH = 0xec "ANDNH" 0x30 NO_THIRD;
    ANDNMH = 0xed "ANDNMH" 0x30 NO_THIRD;
    ANDNML = 0xee "ANDNML" 0x30 NO_THIRD;
    ANDNL = 0xef "ANDNL" 0x30 NO_THIRD;
    JMP = 0xf0 "JMP" 0x40 NO_THIRD;
    JMPB = 0xf1 "JMPB" 0x40 NO_THIRD;
    PUSHJ = 0xf2 "PUSHJ" 0xe0 NO_THIRD;
    PUSHJB = 0xf3 "PUSHJB" 0xe0 NO_THIRD;
    GETA = 0xf4 "GETA" 0x60 NO_THIRD;
    GETAB = 0xf5 "GETAB" 0x60 NO_THIRD;
    PUT = 0xf6 "PUT" 0x02 NO_THIRD;
    PUTI = 0xf7 "PUTI" 0x01 NO_THIRD;
    POP = 0xf8 "POP" 0x80 RJ;
    RESUME = 0xf9 "RESUME" 0x00 NO_THIRD;
    SAVE = 0xfa "SAVE" 0x20 NO_THIRD;
    UNSAVE = 0xfb "UNSAVE" 0x82 NO_THIRD;
    SYNC = 0xfc "SYNC" 0x01 NO_THIRD;
    SWYM = 0xfd "SWYM" 0x00 NO_THIRD;
    GET = 0xfe "GET" 0x20 NO_THIRD;
    TRIP = 0xff "TRIP" 0x0a 255;
}
