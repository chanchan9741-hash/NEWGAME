#include "loc.h"
#include <algorithm>
#include <set>
#include <vector>

static Language g_language = LANG_KO;
static Font g_fontRegular{};
static Font g_fontBold{};
static bool g_fontsLoaded = false;

Language GetLanguage() {
    return g_language;
}

void SetLanguage(Language lang) {
    g_language = lang;
}

void ToggleLanguage() {
    g_language = (g_language == LANG_KO) ? LANG_EN : LANG_KO;
}

const char* TR(const char* ko, const char* en) {
    return (g_language == LANG_KO) ? ko : en;
}

const char* GetAllKoreanGlyphSeed() {
    return
        "가나다라마바사아자차카타파하"
        "각간갇갈감갑갓강갖같개객거건걸검겁것게겨격견결겸경계고곡곤골곱곳공과관광괴교구국군굳굴굶궁권귀규균그극근글금급긍기긴길김깊까깎깔깜깝깨꺼꺾껍껏께꼬꼭꼴꼼꼽꽂꽃꽉꽤꾸꿀꿈끄끈끊끌끔끝끼"
        "나낙낚난날낡남납낫낭낮낯내냄냉냐냥너넉널넓넘넣네녀년념녕노녹논놀농높놓뇌뇨누눈눌눕뉴느는늘늙능늦니"
        "다닥닦단달닭닮담답닷당닿대댁더덕던덜덤덥덧덩덮데도독돈돌돕동돼되두둔둘둥뒤드득든듣들듬듭듯등디"
        "라락란랄람랍랑래랭략량러럭런럴럼럽렁레려력련렬렴령례로록론롤롬롭롱뢰료루룬룰룸룹룽류륙률륭르른를름릇리린릴림립"
        "마막만많말맑맘맙맛망맞맡매맥맨맹머먹먼멀멈멋멍메며면멸명모목몬몰몸몹못몽묘무묵묶문물뭇미민믿밀밉및밑"
        "바박밖반받발밝밟밤밥방밭배백뱀버번벌범법벗베벼벽변별병보복본볼봄봅봉부북분불붉붐붓붕비빈빌빗빚빛빠빵빼뻐뻗뼈뽑뿌뿐"
        "사삭산살삶삼상새색생서석섞선설섬섭성세셔소속손솔솜솟송쇄쇠수숙순술숨숫숭쉬스슨슬슴습승시식신실심십싱싸싹쌀쌍써썩썰쎄쏘쏙쏜쏟쓰쓴쓸씀씌씨"
        "아악안앉않알앓암압앗앙앞애액야약양어억언얻얼엄업없엇엉에여역연열염엽영예오옥온올옮옵옷옹와완왕왜외요욕용우욱운울움웃웅원월위유육윤율융으은을음응의이익인일읽잃임입잇있잉"
        "자작잔잘잠잡잣장잦재쟁저적전절점접정제조족존졸좀좁종좌죄주죽준줄줌줍중쥐즈즉즌즐즘증지직진질짐집짓징짜짝짧째쩌쩍쪽쫓찌찍"
        "차착찬찮찰참창찾채책챙처척천철첨첩청체초촉촌총최추축춘출춤춥충취측층치칙친칠침칩칭"
        "카칸칼캄캐커컨컬컴컵컷케코콘콜콤콩쾌쿠쿨크큰클큼키킬"
        "타탁탄탈탐탑탓탕태택터턱턴털텀테토톤톨통퇴투툴튜트특튼틀틈티팀"
        "파팍판팔팜팝팟팡패팩퍼퍽펄펌페편평폐포폭폰표푸푹풀품풍프플피픽필핍핑"
        "하학한할함합항해핵행향허헌험헤혀현혈협형혜호혹혼홀홈홍화확환활황회획효후훈훌훔훨휘휴흉흐흑흔흘흙흡흥희히힘"
        "갱겠곽괄꾼늑늪닫돋된됩됨둠뒷뜰땔딜딩또랜렌렸릭맵맺뭄뮬벨벤블빙빨샌션셋숲쐐쏩았었엔였옛왔웁웠잿졌챌첫춰캠켰큐탱텃퀘킵탭템툰팅핏했횡휠핫힌"
        "꺾껐껐꾸끈끌끔끼냅넣놓뉜뉘띄뛰랙략릎릴맨멋맺멈멘벳뵀뷘빨뽑뻥섧설셨쉬씌쌓썹쓸씩씬않앉알앓았었엔였옛왔웁웠웹윙짚짝짧째쩌쩍쪽쫓찌찍캘켜켰클킬퀭탱텃퀘킵탭템툰팅펼폈핏했횡휠핫힌"
        "낼눠뉩닳땐떨므브롯폴콧났떠"
        "·→↑◀▶–—×±•|★✓○?";
}

static Font LoadFontWithFallback(const char* primaryPath, const char* secondaryPath, int fontSize, const int* codepoints, int count) {
    const char* paths[4] = {
        primaryPath,
        secondaryPath,
        "assets/font.ttf",
        "C:/Windows/Fonts/gulim.ttc"
    };
    for (int i = 0; i < 4; ++i) {
        if (paths[i] && FileExists(paths[i])) {
            Font f = LoadFontEx(paths[i], fontSize, codepoints, count);
            if (f.texture.id > 0 && f.glyphCount > 0) {
                SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
                return f;
            }
        }
    }
    return GetFontDefault();
}

void InitUIFonts() {
    if (g_fontsLoaded) return;

    std::set<int> cpSet;
    for (int c = 32; c <= 126; ++c) {
        cpSet.insert(c);
    }

    int seedCount = 0;
    int* seedCps = LoadCodepoints(GetAllKoreanGlyphSeed(), &seedCount);
    if (seedCps) {
        for (int i = 0; i < seedCount; ++i) {
            cpSet.insert(seedCps[i]);
        }
        UnloadCodepoints(seedCps);
    }

    std::vector<int> codepoints(cpSet.begin(), cpSet.end());
    g_fontRegular = LoadFontWithFallback("C:/Windows/Fonts/malgun.ttf", "C:/Windows/Fonts/malgunsl.ttf", 36, codepoints.data(), (int)codepoints.size());
    g_fontBold    = LoadFontWithFallback("C:/Windows/Fonts/malgunbd.ttf", "C:/Windows/Fonts/malgun.ttf", 48, codepoints.data(), (int)codepoints.size());
    g_fontsLoaded = true;
}

void UnloadUIFonts() {
    if (!g_fontsLoaded) return;
    if (g_fontRegular.texture.id != GetFontDefault().texture.id) UnloadFont(g_fontRegular);
    if (g_fontBold.texture.id != GetFontDefault().texture.id) UnloadFont(g_fontBold);
    g_fontsLoaded = false;
}

bool AreUIFontsLoaded() {
    return g_fontsLoaded;
}

static Font PickFont(bool bold) {
    if (!g_fontsLoaded) return GetFontDefault();
    return bold ? g_fontBold : g_fontRegular;
}

void DrawTextUI(const char* text, float x, float y, float fontSize, Color col) {
    if (!text) return;
    Font f = PickFont(false);
    DrawTextEx(f, text, Vector2{ x, y }, fontSize, 0.5f, col);
}

void DrawTextBold(const char* text, float x, float y, float fontSize, Color col) {
    if (!text) return;
    Font f = PickFont(true);
    DrawTextEx(f, text, Vector2{ x, y }, fontSize, 0.5f, col);
}

void DrawTextShadow(const char* text, float x, float y, float fontSize, Color col, bool bold) {
    if (!text) return;
    Font f = PickFont(bold);
    Color sh = Color{ 8, 8, 10, (unsigned char)std::min(220, (int)col.a) };
    DrawTextEx(f, text, Vector2{ x + 1.5f, y + 1.5f }, fontSize, 0.5f, sh);
    DrawTextEx(f, text, Vector2{ x, y }, fontSize, 0.5f, col);
}

Vector2 MeasureTextUI(const char* text, float fontSize, bool bold) {
    if (!text) return Vector2{ 0, 0 };
    Font f = PickFont(bold);
    return MeasureTextEx(f, text, fontSize, 0.5f);
}

void DrawTextCentered(const char* text, Rectangle rect, float fontSize, Color col, bool bold, bool shadow) {
    if (!text) return;
    Vector2 sz = MeasureTextUI(text, fontSize, bold);
    float tx = rect.x + (rect.width - sz.x) * 0.5f;
    float ty = rect.y + (rect.height - sz.y) * 0.5f;
    if (shadow) DrawTextShadow(text, tx, ty, fontSize, col, bold);
    else if (bold) DrawTextBold(text, tx, ty, fontSize, col);
    else DrawTextUI(text, tx, ty, fontSize, col);
}

void DrawTextPill(const char* text, float centerX, float y, float fontSize, Color textCol, Color bgCol) {
    if (!text || text[0] == '\0') return;
    Vector2 sz = MeasureTextUI(text, fontSize, false);
    float padX = 6.0f;
    float padY = 2.0f;
    Rectangle pill = { centerX - sz.x * 0.5f - padX, y - padY, sz.x + padX * 2.0f, sz.y + padY * 2.0f };
    DrawRectangleRounded(pill, 0.45f, 4, bgCol);
    DrawTextUI(text, pill.x + padX, y, fontSize, textCol);
}
