// =====================================================================
//  貪食蛇 — 開場動畫 + 登入畫面（原生 Windows 版．逐行註解學習版）
//
//  編譯（MinGW-w64 / MSYS2）：
//      g++ -std=c++17 -O2 -Wall main_win.cpp -o snake.exe
//
//  編譯（MSVC，在「Developer Command Prompt」中）：
//      cl /std:c++17 /utf-8 /EHsc /O2 /W4 main_win.cpp /Fe:snake.exe
//      ※ /utf-8 不可省略，否則程式碼裡的中文字串會被當成 Big5 解讀而亂碼
//
//  需要：Windows 10 1703 以上（要有 VT 序列支援）
//  強烈建議用 Windows Terminal 執行，舊的 cmd.exe 對框線字元支援不完整
// =====================================================================

#define NOMINMAX                                                    // 阻止 windows.h 定義 min/max 巨集，那會跟 C++ 標準函式庫打架
#define WIN32_LEAN_AND_MEAN                                         // 少載入一堆用不到的舊 Windows 標頭檔，加快編譯

#include <cstdio>              // C 風格輸出：printf、fputs、fflush、stdout、stderr
#include <string>              // std::string 字串類別
#include <thread>              // std::this_thread::sleep_for，動畫的延遲靠它
#include <chrono>              // 時間單位 std::chrono::milliseconds

#include <windows.h>           // Win32 API：主控台控制、控制代碼、SetConsoleMode 等
#include <conio.h>             // _getch()、_kbhit()，直接讀取按鍵不經過行緩衝
#include <io.h>                // _isatty()，判斷 stdin 是否接在主控台上

// ---------------------------------------------------------------------
//  1. ANSI 控制碼
//
//  這一整段跟 Linux 版「一字不差」。Windows 10 1703 之後的主控台也支援
//  VT（virtual terminal）序列，只是必須先用 SetConsoleMode() 開啟這個
//  功能，見下面的 TerminalGuard 建構子。
// ---------------------------------------------------------------------
namespace ansi {                                                    // 開一個命名空間，避免函式名稱跟別人撞名

void clearScreen()        { std::fputs("\x1b[2J", stdout); }        // 印出「清空整個螢幕」的控制碼
void moveTo(int r, int c) { std::printf("\x1b[%d;%dH", r, c); }     // 把游標移到第 r 列第 c 欄（兩者都從 1 開始算）
void gray(int level)      { std::printf("\x1b[38;5;%dm", level); }  // 設定前景色為 256 色模式的第 level 號（232~255 是灰階）
void reset()              { std::fputs("\x1b[0m", stdout); }        // 取消所有顏色與樣式設定
void hideCursor()         { std::fputs("\x1b[?25l", stdout); }      // 隱藏游標
void showCursor()         { std::fputs("\x1b[?25h", stdout); }      // 顯示游標
void flush()              { std::fflush(stdout); }                  // 強制把緩衝區內容送到主控台（不呼叫的話畫面不會即時更新）

}  // namespace ansi                                                // 命名空間結束

void sleepMs(int ms) {                                              // 定義一個「暫停幾毫秒」的小工具函式
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));     // 讓目前這條執行緒睡 ms 毫秒（這行是標準 C++，跨平台通用）
}                                                                   // 函式結束

// ---------------------------------------------------------------------
//  2. TerminalGuard —— RAII，Windows 版
//
//  跟 Linux 版職責完全相同：接管主控台狀態，離開時保證還原。差別只在
//  底層 API：
//      Linux                      Windows
//      tcgetattr / tcsetattr  →   GetConsoleMode / SetConsoleMode
//      （UTF-8 是預設）         →   SetConsoleOutputCP(CP_UTF8)
//      （ANSI 一律可用）        →   要手動開 ENABLE_VIRTUAL_TERMINAL_PROCESSING
// ---------------------------------------------------------------------
class TerminalGuard {                                               // 宣告一個類別，負責「接管並還原」主控台狀態
public:                                                             // 以下成員外部可以存取

    TerminalGuard() {                                               // 建構子：物件被建立的瞬間自動執行
        hOut_ = GetStdHandle(STD_OUTPUT_HANDLE);                    // 取得標準輸出的控制代碼（handle），Win32 API 都要靠它指定對象

        originalCP_   = GetConsoleOutputCP();                       // 備份目前的輸出字碼頁（繁中 Windows 通常是 950 = Big5）
        originalMode_ = 0;                                          // 先歸零，萬一下一行失敗也不會是垃圾值
        GetConsoleMode(hOut_, &originalMode_);                      // 備份目前的主控台輸出模式旗標

        SetConsoleOutputCP(CP_UTF8);                                // 把輸出字碼頁切成 UTF-8（65001），中文和框線字元才不會亂碼

        DWORD mode = originalMode_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING;  // 在原本的旗標上「或」進 VT 處理旗標
        vtEnabled_ = (SetConsoleMode(hOut_, mode) != 0);            // 套用；回傳 0 代表失敗（系統太舊），記下來給 main 檢查

        std::fputs("\x1b[?1049h", stdout);                          // 切到備用畫面緩衝區；不支援的主控台會直接忽略這個序列
        ansi::hideCursor();                                         // 隱藏游標
        ansi::clearScreen();                                        // 清空畫面
        ansi::flush();                                              // 把上面這些控制碼實際送出去
    }                                                               // 建構子結束

    ~TerminalGuard() {                                              // 解構子：物件離開作用域時自動執行
        ansi::reset();                                              // 清掉顏色設定
        ansi::showCursor();                                         // 把游標顯示回來
        std::fputs("\x1b[?1049l", stdout);                          // 離開備用畫面
        ansi::clearScreen();                                        // 保險：萬一備用畫面不支援，至少把殘留畫面清乾淨
        ansi::moveTo(1, 1);                                         // 游標移回左上角
        ansi::flush();                                              // 送出

        SetConsoleMode(hOut_, originalMode_);                       // 還原主控台輸出模式
        SetConsoleOutputCP(originalCP_);                            // 還原字碼頁，否則使用者之後在同一個視窗看中文會怪怪的
    }                                                               // 解構子結束

    TerminalGuard(const TerminalGuard&)            = delete;        // 禁止複製建構：這物件代表獨佔的主控台狀態，複製會讓解構子跑兩次
    TerminalGuard& operator=(const TerminalGuard&) = delete;        // 禁止複製賦值，理由同上

    bool vtEnabled() const { return vtEnabled_; }                   // 讓外面查詢 VT 是否成功開啟

private:                                                            // 以下成員只有類別內部能存取

    HANDLE hOut_        = nullptr;                                  // 標準輸出的控制代碼
    DWORD  originalMode_ = 0;                                       // 原本的主控台模式旗標備份
    UINT   originalCP_   = 0;                                       // 原本的輸出字碼頁備份
    bool   vtEnabled_    = false;                                   // VT 序列是否成功啟用
};                                                                  // 類別定義結束（注意 class 後面要有分號）

// ---------------------------------------------------------------------
//  3. 版面工具
// ---------------------------------------------------------------------
struct TermSize {                                                   // 用來一次回傳「列數」與「欄數」兩個值的小結構
    int rows;                                                       // 主控台有幾列（高度）
    int cols;                                                       // 主控台有幾欄（寬度）
};                                                                  // 結構定義結束

TermSize termSize() {                                               // 查詢目前主控台視窗大小
    CONSOLE_SCREEN_BUFFER_INFO csbi{};                              // 準備接收資訊的結構，{} 表示初始化為全 0
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);                     // 取得標準輸出控制代碼
    if (!GetConsoleScreenBufferInfo(h, &csbi)) {                    // 向系統查詢；失敗回傳 0
        return {24, 80};                                            // 取不到就退回傳統預設值 24 列 × 80 欄
    }                                                               // if 結束

    // 注意：要用 srWindow（可見視窗範圍）而不是 dwSize（緩衝區大小）。
    // 緩衝區通常比視窗高很多（那就是捲軸的來源），用錯會讓內容畫到看不到的地方。
    const int cols = csbi.srWindow.Right  - csbi.srWindow.Left + 1; // 右邊界減左邊界再加 1 才是實際欄數
    const int rows = csbi.srWindow.Bottom - csbi.srWindow.Top  + 1; // 下邊界減上邊界再加 1 才是實際列數

    if (cols <= 0 || rows <= 0) return {24, 80};                    // 拿到不合理的值就用預設
    return {rows, cols};                                            // 包成 TermSize 回傳
}                                                                   // 函式結束

std::string repeat(const std::string& unit, int times) {            // 把某段字串重複 times 次，用來畫邊框線
    std::string out;                                                // 準備結果字串（一開始是空的）
    if (times <= 0) return out;                                     // 次數不合理就回傳空字串，避免下面 reserve 收到怪值
    out.reserve(unit.size() * static_cast<size_t>(times));          // 先一次配置足夠記憶體，避免迴圈中反覆重新配置
    for (int i = 0; i < times; ++i) out += unit;                    // 重複串接 times 次
    return out;                                                     // 回傳結果（編譯器會做移動最佳化，不會真的複製一份）
}                                                                   // 函式結束

// ---------------------------------------------------------------------
//  4. 鍵盤輸入 —— 這裡是 Windows 版真正比 Linux 版「簡單」的地方
//
//  Linux 上方向鍵送出的是「ESC + [ + A」這種序列，開頭跟單獨按 Esc 一樣，
//  所以要用 poll() 檢查後面還有沒有位元組才能區分。
//
//  Windows 的 _getch() 不一樣：方向鍵、F1~F12 這類特殊鍵會先回傳一個
//  0 或 224 的前綴位元組，再回傳實際鍵碼。而 Esc 就乾乾淨淨地回傳 27。
//  兩者天生就分得開，不需要計時猜測。
// ---------------------------------------------------------------------
enum class KeyType { Char, Enter, Tab, Backspace, Escape, Other };  // 用列舉表示按鍵的種類

struct Key {                                                        // 把「種類」和「字元內容」打包在一起
    KeyType type;                                                   // 這次按了哪一類的鍵
    char    ch;                                                     // 若 type 是 Char，這裡才有意義
};                                                                  // 結構定義結束

Key readKey() {                                                     // 阻塞等待使用者按一個鍵，並翻譯成上面的 Key
    const int c = _getch();                                         // 讀一個位元組；不回顯、不等 Enter

    if (c == 0 || c == 224) {                                       // 0 和 224(0xE0) 是特殊鍵的前綴
        _getch();                                                   // 把緊接著的第二個位元組讀掉丟棄，否則會被誤判成一般字元
        return {KeyType::Other, 0};                                 // 方向鍵等等目前用不到，回報 Other
    }                                                               // if 結束

    if (c == 27)              return {KeyType::Escape,    0};       // 27 = ESC
    if (c == 13 || c == 10)   return {KeyType::Enter,     0};       // Windows 的 Enter 是 13(CR)，順便也接受 10(LF)
    if (c == 9)               return {KeyType::Tab,       0};       // 9 = Tab
    if (c == 8 || c == 127)   return {KeyType::Backspace, 0};       // Windows 的 Backspace 是 8(BS)，順便也接受 127(DEL)

    if (c >= 32 && c < 127) {                                       // 可見的 ASCII 範圍（32 是空格、126 是 ~）
        return {KeyType::Char, static_cast<char>(c)};               // 轉成 char 後回報為一般字元
    }                                                               // if 結束

    return {KeyType::Other, 0};                                     // 其他控制字元一律忽略
}                                                                   // 函式結束

// ---------------------------------------------------------------------
//  5. 開場動畫
//
//  作法是把同一行文字用越來越亮的灰階重複印在同一個位置，造成浮現的錯覺。
//  256 色模式裡 232（近黑）到 255（近白）剛好是 24 階的灰階漸層。
//
//  注意「貪食蛇」是全形字，每個字佔 2 欄而不是 1 欄。算置中位置時要用
//  「顯示寬度」而不是 std::string::size()——後者回傳的是位元組數，
//  UTF-8 下每個中文字是 3 個位元組，用它算會嚴重偏掉。
// ---------------------------------------------------------------------
void playOpening() {                                                // 播放開場動畫
    const std::string title = "貪 食 蛇";                            // 要顯示的標題文字（字之間插空格讓它鬆一點）
    const int titleCols = 8;                                        // 顯示寬度：3 個全形字佔 6 欄 + 2 個半形空格佔 2 欄

    const TermSize sz = termSize();                                 // 取得主控台大小
    const int row = sz.rows / 2;                                    // 垂直置中：放在中間那一列
    const int col = (sz.cols - titleCols) / 2 + 1;                  // 水平置中：(總寬 - 文字寬) / 2，+1 是因為欄號從 1 開始

    auto draw = [&](int level) {                                    // 定義一個 lambda（就地小函式），[&] 表示可以直接用外面的變數
        ansi::moveTo(row, col);                                     // 每次都移回同一個位置，才會是覆蓋而不是往下捲
        ansi::gray(level);                                          // 設定這一幀的灰階亮度
        std::fputs(title.c_str(), stdout);                          // 印出標題（c_str() 取得 C 風格的 const char*）
        ansi::reset();                                              // 立刻取消顏色設定，避免影響後續輸出
        ansi::flush();                                              // 送出，這一幀才會真的出現在畫面上
    };                                                              // lambda 定義結束（是個變數，所以要有分號）

    for (int g = 232; g <= 255; ++g) { draw(g); sleepMs(28); }      // 由暗到亮：浮現
    sleepMs(700);                                                   // 在最亮的狀態停留 0.7 秒
    for (int g = 255; g >= 232; --g) { draw(g); sleepMs(22); }      // 由亮到暗：淡出（稍快一點，感覺比較俐落）

    ansi::clearScreen();                                            // 清空畫面
    ansi::flush();                                                  // 送出
    sleepMs(200);                                                   // 空白停頓一下再進登入畫面
}                                                                   // 函式結束

// ---------------------------------------------------------------------
//  6. 登入畫面
//
//  從這裡到檔案結尾，除了輸入處理換成 readKey() 之外，跟 Linux 版
//  幾乎一模一樣——因為這些都是純 C++ 標準語法，不碰作業系統 API。
// ---------------------------------------------------------------------
struct LoginBox {                                                   // 記錄登入框的位置與大小，後面要靠它算欄位座標
    int row;                                                        // 外框左上角所在的列
    int col;                                                        // 外框左上角所在的欄
    int innerWidth;                                                 // 框內部的寬度（不含左右兩條邊框）
};                                                                  // 結構定義結束

LoginBox drawLoginBox() {                                           // 畫出登入框，並回傳它的位置資訊
    const int innerWidth = 40;                                      // 框內寬度固定 40 欄
    const TermSize sz = termSize();                                 // 取得主控台大小

    LoginBox box{};                                                 // 準備要回傳的結構，初始化為 0
    box.innerWidth = innerWidth;                                    // 記下內寬
    box.row = sz.rows / 2 - 5;                                      // 讓整個框（共 9 列）大致垂直置中
    if (box.row < 1) box.row = 1;                                   // 視窗太矮的話至少從第 1 列開始，避免畫到畫面外
    box.col = (sz.cols - (innerWidth + 2)) / 2 + 1;                 // 水平置中，+2 是左右兩條邊框各佔 1 欄
    if (box.col < 1) box.col = 1;                                   // 視窗太窄同理

    const std::string blank = repeat(" ", innerWidth);              // 預先做好一整列的空白，畫框內用

    ansi::gray(250);                                                // 邊框用偏亮的灰
    ansi::moveTo(box.row, box.col);                                 // 移到框的左上角
    std::printf("┌%s┐", repeat("─", innerWidth).c_str());           // 畫頂邊：左上角 + 橫線 + 右上角
    for (int i = 1; i <= 7; ++i) {                                  // 中間 7 列
        ansi::moveTo(box.row + i, box.col);                         // 移到該列的起點
        std::printf("│%s│", blank.c_str());                         // 畫左邊框 + 空白 + 右邊框
    }                                                               // 迴圈結束
    ansi::moveTo(box.row + 8, box.col);                             // 移到框的左下角
    std::printf("└%s┘", repeat("─", innerWidth).c_str());           // 畫底邊

    ansi::moveTo(box.row + 2, box.col + (innerWidth - 8) / 2 + 1);  // 移到框內置中的位置（8 是標題的顯示寬度）
    ansi::gray(255);                                                // 標題用最亮的白
    std::fputs("貪 食 蛇", stdout);                                  // 印出標題

    ansi::gray(250);                                                // 標籤用一般亮度
    ansi::moveTo(box.row + 4, box.col + 4);                         // 移到帳號欄那一列，左邊留 4 欄邊距
    std::fputs("帳號：", stdout);                                    // 印出標籤（顯示寬度 6 欄：2 個中文字 + 1 個全形冒號）
    ansi::gray(240);                                                // 底線用暗一點的灰
    std::fputs(repeat("─", 24).c_str(), stdout);                    // 畫出 24 欄長的輸入底線

    ansi::gray(250);                                                // 恢復標籤亮度
    ansi::moveTo(box.row + 5, box.col + 4);                         // 移到密碼欄那一列
    std::fputs("密碼：", stdout);                                    // 印出標籤
    ansi::gray(240);                                                // 底線灰度
    std::fputs(repeat("─", 24).c_str(), stdout);                    // 畫出底線

    ansi::moveTo(box.row + 7, box.col + 4);                         // 移到框內最下方，放操作提示
    ansi::gray(243);                                                // 提示文字用中間亮度，不搶眼
    std::fputs("Tab 切換欄位    Enter 送出    Esc 離開", stdout);     // 印出按鍵說明

    ansi::reset();                                                  // 清掉顏色設定
    ansi::flush();                                                  // 一次把整個框送到畫面上
    return box;                                                     // 把位置資訊回傳給呼叫者
}                                                                   // 函式結束

enum class FieldExit { Submit, Next, Cancel };                      // 用列舉表示「輸入欄位是怎麼結束的」：送出／切換／取消

FieldExit readField(int row, int col, std::string& buffer, size_t maxLen, bool mask) {  // 讀取一個輸入欄位；buffer 用參考傳入所以能直接改到外面的字串
    ansi::showCursor();                                             // 輸入時把游標顯示出來，使用者才知道打字位置

    auto redraw = [&]() {                                           // 定義一個 lambda 負責重畫整個欄位內容
        ansi::moveTo(row, col);                                     // 移到欄位起點
        ansi::gray(255);                                            // 已輸入的內容用最亮的白
        if (mask) {                                                 // 如果是密碼欄
            std::fputs(repeat("*", static_cast<int>(buffer.size())).c_str(), stdout);  // 有幾個字就印幾個星號
        } else {                                                    // 否則是帳號欄
            std::fputs(buffer.c_str(), stdout);                     // 直接印出實際內容
        }                                                           // if 結束
        ansi::gray(240);                                            // 換成暗灰
        std::fputs(repeat("─", static_cast<int>(maxLen - buffer.size())).c_str(), stdout);  // 補上剩餘長度的底線，這樣按 Backspace 時舊字才會被蓋掉
        ansi::moveTo(row, col + static_cast<int>(buffer.size()));   // 把游標移回輸入位置的正後方
        ansi::flush();                                              // 送出這次重畫
    };                                                              // lambda 結束

    redraw();                                                       // 先畫一次初始狀態

    while (true) {                                                  // 一直讀按鍵，直到出現結束條件才 return
        const Key key = readKey();                                  // 等使用者按一個鍵，並取得翻譯後的結果

        if (key.type == KeyType::Escape) {                          // 按了 Esc
            ansi::hideCursor();                                     // 藏游標
            return FieldExit::Cancel;                               // 回報「使用者取消」
        }                                                           // if 結束
        if (key.type == KeyType::Enter) {                           // 按了 Enter
            ansi::hideCursor();                                     // 藏游標
            return FieldExit::Submit;                               // 回報「送出」
        }                                                           // if 結束
        if (key.type == KeyType::Tab) {                             // 按了 Tab
            ansi::hideCursor();                                     // 藏游標
            return FieldExit::Next;                                 // 回報「切換到下一欄」
        }                                                           // if 結束
        if (key.type == KeyType::Backspace) {                       // 按了 Backspace
            if (!buffer.empty()) {                                  // 只有還有字的時候才需要刪
                buffer.pop_back();                                  // 移除字串最後一個字元
                redraw();                                           // 重畫欄位
            }                                                       // if 結束
            continue;                                               // 處理完，回到迴圈頂端
        }                                                           // if 結束
        if (key.type == KeyType::Char && buffer.size() < maxLen) {  // 一般字元，而且還沒超過長度上限
            buffer.push_back(key.ch);                               // 把字元加到字串尾端
            redraw();                                               // 重畫欄位
        }                                                           // if 結束（KeyType::Other 會自然被忽略）
    }                                                               // while 結束
}                                                                   // 函式結束

struct Credentials {                                                // 打包登入畫面的輸出結果
    std::string username;                                           // 使用者輸入的帳號
    std::string password;                                           // 使用者輸入的密碼
    bool        cancelled = false;                                  // 是否按 Esc 取消了（預設 false）
};                                                                  // 結構定義結束

Credentials runLoginScreen() {                                      // 執行整個登入畫面流程
    const LoginBox box = drawLoginBox();                            // 先畫出框，並拿到它的座標
    const int fieldCol = box.col + 4 + 6;                           // 輸入位置 = 框左緣 + 4 欄邊距 + 6 欄標籤寬度

    Credentials cred;                                               // 準備存放結果
    int focus = 0;                                                  // 目前焦點在哪一欄：0 = 帳號，1 = 密碼

    while (true) {                                                  // 無窮迴圈，直到使用者送出或取消才 return 離開
        const bool onPassword = (focus == 1);                       // 判斷現在是不是在密碼欄
        const int  row = box.row + 4 + focus;                       // 帳號在 box.row+4、密碼在 box.row+5，剛好差 focus
        std::string& target = onPassword ? cred.password : cred.username;  // 用參考指向要填入的那個字串，避免寫兩套程式碼

        const FieldExit exitBy = readField(row, fieldCol, target, 24, onPassword);  // 進入該欄位讀取；密碼欄要遮罩所以直接把 onPassword 傳給 mask

        if (exitBy == FieldExit::Cancel) {                          // 使用者按了 Esc
            cred.cancelled = true;                                  // 標記為取消
            return cred;                                            // 立刻回傳
        }                                                           // if 結束
        if (exitBy == FieldExit::Next) {                            // 使用者按了 Tab
            focus = 1 - focus;                                      // 在 0 和 1 之間切換（小技巧：1-0=1、1-1=0）
            continue;                                               // 回到迴圈頂端，進入另一個欄位
        }                                                           // if 結束

        if (!onPassword) {                                          // 走到這代表按了 Enter；如果人還在帳號欄
            focus = 1;                                              // 就往下跳到密碼欄（符合一般登入表單的習慣）
            continue;                                               // 回到迴圈頂端
        }                                                           // if 結束

        if (cred.username.empty() || cred.password.empty()) {       // 在密碼欄按 Enter，但有欄位是空的
            ansi::moveTo(box.row + 6, box.col + 4);                 // 移到提示列上方那一列
            ansi::gray(255);                                        // 用亮色讓警告明顯
            std::fputs("帳號與密碼都不能空白", stdout);                // 印出錯誤訊息
            ansi::reset();                                          // 清掉顏色
            ansi::flush();                                          // 送出
            focus = cred.username.empty() ? 0 : 1;                  // 把焦點移到空著的那一欄
            continue;                                               // 回到迴圈頂端重新輸入
        }                                                           // if 結束

        return cred;                                                // 兩欄都有值，回傳結果
    }                                                               // while 結束
}                                                                   // 函式結束

// ---------------------------------------------------------------------
//  7. main
// ---------------------------------------------------------------------
int main() {                                                        // 程式進入點
    if (!_isatty(_fileno(stdin))) {                                 // 檢查 stdin 是不是真的接在主控台上（Windows 版的 isatty 前面要加底線）
        std::fputs("這支程式需要在主控台中直接執行。\n", stderr);      // 印錯誤訊息到 stderr
        return 1;                                                   // 非 0 的回傳值代表執行失敗
    }                                                               // if 結束

    TerminalGuard term;                                             // 建立守衛物件：這一行就接管了主控台，離開 main 時會自動還原

    if (!term.vtEnabled()) {                                        // 如果 VT 序列開不起來（Windows 版本太舊）
        std::fputs("此主控台不支援 VT 序列，請改用 Windows Terminal 或升級到 Windows 10 1703 以上。\n", stderr);  // 說明原因
        return 1;                                                   // 直接結束；term 的解構子仍會把狀態還原乾淨
    }                                                               // if 結束

    playOpening();                                                  // 播放開場動畫

    const Credentials cred = runLoginScreen();                      // 顯示登入畫面並等待使用者輸入

    // ---- 這裡是下一步要接的地方 ----
    // 目前只把輸入結果顯示出來，還沒有做任何驗證。
    // 之後會換成：查詢 SQLite 的 users 資料表 →
    // 用 libsodium 的 crypto_pwhash_str_verify() 比對密碼雜湊 →
    // 成功就進入遊戲主選單。
    ansi::clearScreen();                                            // 清空畫面
    const TermSize sz = termSize();                                 // 重新取得主控台大小（使用者可能中途縮放視窗）
    ansi::moveTo(sz.rows / 2, sz.cols / 2 - 14);                    // 移到畫面中央偏左，讓文字大致置中
    ansi::gray(255);                                                // 用亮白
    if (cred.cancelled) {                                           // 如果是取消離開
        std::fputs("已取消登入。", stdout);                           // 顯示取消訊息
    } else {                                                        // 否則是正常送出
        std::printf("收到帳號：%s（密碼 %zu 碼）",                     // 顯示帳號，密碼只顯示長度不顯示內容
                    cred.username.c_str(), cred.password.size());   // %zu 是 size_t 專用的格式指定字元
    }                                                               // if 結束
    ansi::moveTo(sz.rows / 2 + 2, sz.cols / 2 - 14);                // 往下移兩列
    ansi::gray(243);                                                // 用較暗的灰
    std::fputs("按任意鍵結束…", stdout);                              // 提示使用者
    ansi::reset();                                                  // 清掉顏色
    ansi::flush();                                                  // 送出

    readKey();                                                      // 阻塞等待使用者按任何一個鍵（回傳值不需要，直接丟棄）

    return 0;                                                       // 正常結束；term 的解構子會在這一行之後自動把主控台還原乾淨
}                                                                   // main 結束