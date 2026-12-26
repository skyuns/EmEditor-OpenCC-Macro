# 更新日誌 (Changelog)

所有關於 OpenCC for EmEditor 巨集的重大變更與更新都會記錄於此文件中。

* **v0.46.3（2026/12/26｜Antigravity 代筆）**：最佳化 `checkPhraseLogic`（改用 `charCodeAt` 逐字比對與預建 `Uint8Array` 邊界查表，避免 `substring` 配置）；同步官方 `BYVoid/OpenCC` 詞庫至 `342cfd2`（`STPhrases`／`TWPhrases`／`TWPhrasesRev`）；補回 `T2S.jsee` UTF-8 BOM 並移除 E 區冗餘 `這么 → 這么` 規則。

## [v0.46.2] - TW2S 對齊 OpenCC（TWVariantsRev 優先序與 TWVariantsRevPhrases） 2026-12-26

* **修正：TW2S 台灣異體字反向轉換對齊官方 OpenCC**
  調整 `T2S.jsee`、`S2T.jsee`、`S2TWP.jsee`、`TW2SP.jsee`、`BoostCVT.jsee`、`BoostCVT.cs` 與 `plugin/BoostCVT_Core.hpp`：將 `TWVariantsRev` 反向單字優先序移至 `TSCharacters` 之前（修正 `顎→腭`、`鯰→鲇` 等）、於 `T2S.jsee` 位元組級嵌入官方 `TWVariantsRevPhrases.txt`（1,130 筆，修正 `著作`/`著名`/`著書` 等防護短語，支援 `dictionary/TWVariantsRevPhrases.txt` 外部覆寫），並補齊多字 `TSPhrases` 衍生之台灣字形鍵（不影響 `Alt` 純 T2S 與 `F` 區）。

* **文件與版本同步**
  統一相關檔案版本號為 `v0.46.2`；更新 `README.md` 效能評測表（實測 `EmEditor 官方外掛` 與 `OpenCC_T2S.dll` 外掛皆約 2 秒、`opencc-1.4.2-dev54 (553a897)`）、功能支援度比對表與 `dictionary/` 說明。由 Antigravity 代理更新與發布。

## [v0.46.0] - Native C++ EmEditor 原生外掛雙棲架構與 MSVC 自動化建置 2026-12-21

* **新增：原生 64 位元外掛與雙棲轉換架構 (Native C++ Plugin & Dual-Engine Architecture)**
新增基於 EmEditor Plug-in SDK v26.5.0（C++17）的 `BoostCVT_Plugin.dll`，大檔轉換改走行程內原生 Win32 多執行緒（`CreateThread`，無 `libwinpthread` 依賴）引擎，直接透過 `EE_GET_SEL_TEXTW` / `EE_INSERT_STRINGW` 讀寫文件記憶體，不再依賴 `BoostCVT.jsee`、不啟動 PowerShell／.NET 且零剪貼簿接觸。轉換 1GB 文字檔，可在 3 秒內完成。

* **優化：T2S.jsee 無痛分流呼叫與平滑降級 (Seamless Routing & Graceful Fallback)**
僅更新 `T2S.jsee` 分流呼叫點（其餘詞庫、註解與邏輯零更動）。大檔轉換（`wParam = 1`）優先呼叫原生外掛，未掛載或錯誤時自動降級回舊版流程；外部詞典載入（`wParam = 2`）優先由外掛處理，無較新詞典且未開結巴時直接零剪貼簿回傳，有更新或結巴模式才寫入 9 區塊 `|||BLOCK_SEP|||` 並自動還原剪貼簿。

* **優化：GitHub Actions MSVC 雲端建置與體積瘦身 (MSVC CI Build & Size Optimization)**
新增 `.github/workflows/build-msvc.yml`，透過 GitHub 官方 `windows-latest` 以 MSVC x64 `/O2 /MD /GL /LTCG` 建置並修正 `BoostCVT_Core.hpp` 的執行緒回呼相容性。檔案體積由 MinGW-w64 靜態版 446 KB／MSVC `/MT` 428.5 KB 瘦身至 260 KB，VirusTotal 掃描 0/68 全數通過。

* **開發說明**
本版 C++ EmEditor 原生外掛方案，完全由 Antigravity Gemini Neon 與 Github 自動產生。需於 EmEditor「外掛程式 → 自訂外掛程式」加入 `BoostCVT_Plugin.dll` 啟用加速；MSVC `/MD` 版若於全新 Windows 環境無法載入，安裝 Microsoft Visual C++ 2015–2022 Redistributable (x64) 即可。

<img width="1172" height="247" alt="image" src="https://github.com/user-attachments/assets/a6d93294-519d-46d4-b73b-f118cb7c5c5a" />

<img width="1440" height="810" alt="image" src="https://github.com/user-attachments/assets/5c658dab-075c-4dd7-a620-2b3ff6b6724d" />

## [v0.45.1] - BoostCVT 效能架構全面重構與結巴引擎深度加速 2026-12-02

* **優化：L2 單字扁平查表、L1 前瞻遮罩與原生剪貼簿零中繼平行 I/O (Flat Lookup Table & Zero-Buffer Parallel Clipboard I/O)**
為 65,536 個 BMP 字元建立單一扁平 `int[]` 查表並編碼高頻字 L1 前瞻遮罩，併入相容字惰性觸發旗標，大幅減少 Trie 走訪與 99.9% 無效預掃描；同時改採多執行緒平行讀取與直寫原生 `GlobalAlloc` 剪貼簿記憶體，消滅約 700MB 的中繼緩衝配置與二次複製。

* **優化：語法邏輯預編譯與 JSEE 交接精簡 (Compiled ContextLogic & JSEE Overhead Reduction)**
將 `ContextLogic` 規則預編譯為位元遮罩與開放定址雜湊表，搭配長度短路排序與零配置比對函式；`T2S.jsee` 與 `BoostCVT.jsee` 則透過傳遞既有字數（`txtlen`）、重用設定資料、改用 O(1) `sel.IsEmpty` 及將外部檢查移出迴圈，降低 COM 與啟動開銷。

* **優化：結巴分詞 Trie 扁平化、HMM 零切割解析與純 OpenCC 查表 (Open-Addressing Trie & Zero-Split HMM Pipeline)**
`TrieNode` 升級為 2 次冪開放定址雜湊表並多執行緒零鎖平行載入 58 萬詞典與預計算分數；HMM 改用零切割解析與靜態展開的 4 狀態 `RunViterbi`，並獨立建立 256KB 純 OpenCC 扁平查表直寫輸出，消滅 `StringBuilder` 配置與重複走樹。

* **開發說明**
本版 C# 架構重構、效能分析與最佳化方案，由 Antigravity Gemini Neon 完成。核心轉換邏輯、詞庫規則、取代結果與計數維持 100% 位元級一致，純粹從記憶體存取、快取親和性與演算法結構達成 C# 提速。


## [v0.44] - Trie 引擎強化、規則解析精簡與整體效能提升 2026-09-06

* **優化：全 Trie 雙層 FastMask 加速架構 (Dual-Layer Trie FastMask Architecture)**
重構 Trie 詞典匹配流程，導入雙層 FastMask 預篩機制，減少無效節點搜尋與字串比對次數，提升大型詞庫與大檔案轉換效率。

* **優化：JSEE 結構化規則載入與 ContextLogic 範圍解析 (Structured Rule Loading & Scoped ContextLogic)**
重新整理規則載入流程，簡化資料擷取與預處理架構，同時導入限定範圍的 ContextLogic 分析機制，降低不必要的前後文掃描與運算負擔。

* **優化：雙端架構一致性與執行效能改善 (Cross-Platform Consistency & Performance Optimization)**
C# 與 v8 核心邏輯及規則解析流程改善，確保各運作模式輸出結果一致，並持續降低記憶體配置與提升整體轉換速度。

* **開發說明**
本版部分架構重構、效能分析與最佳化方案，由 Microsoft Copilot GPT-5.6 深度思考模式協助完成。

## [v0.43] - 雙端架構同步：CJK 相容字處理、微型規則解譯與原生交握優化 2026-07-01
* **新增：跨端 CJK 相容字安全閘道(Compatibility Ideographs Normalization)**
因 OpenCC 轉換行為調整，新版在轉換前，C# 與 v8 前端也同時切入安全預處理閘道。利用自製扁平化陣列與高效率的 Map 結構，在不破壞原文字串內碼索引的前提下，直接掃描 U+F900 ~ U+FAFF 區間與平面 2 的高位代理字。一旦命中，原地執行字元重組（利用極速陣列拼接），在文字送入 Trie 樹匹配前完成正規化，解決因相容字與標準字內碼不同，造成精確詞條無法命中或轉換後遺失字形。

* **優化：自研語境邏輯解譯器與強型別虛擬化 (Custom Native Context Interpreter)**
架構重構：取消 C# 端原有的 CodeDOM 執行期動態編譯，並解決 v8 端於運行時頻繁進行字串切割所產生的記憶體配置與垃圾回收（GC）壓力。新版改採自研的「微型規則解譯器（Interpreter）」架構，於準備階段提前將前端 JavaScript 複雜語法解析為強型別的內部規則物件。執行期轉換時，雙端直接以開銷極低的 for 迴圈搭配原生條件定址進行規則匹配，擺脫 .NET DOM 編譯器在初始化時可能觸發的權限問題與效能 regressions。
  * 新版語法：*ContextLogicData = { "單字元金鑰": [ "條件判斷式 1 => 替換目標 1", "條件判斷式 2 => 替換目標 2", "default => 預設替換目標" ] };*
  * 金鑰（Key）：必須是單一中文字元，也可以寫成十六進位的 Unicode 內碼字串

* **優化：PhraseLogic 規則樹形預編譯與定向定錨 + 短語邊界防火牆與標點穿越阻斷(PhraseLogic Rule Tree Pre-compilation + Punctuation Barrier & Window Truncation)**
新版對 PhraseLogic 實施「預編譯化」管理。在詞典加載階段，系統即直接將短語邏輯拆解並結構化，預先封裝至 Trie 樹根節點的專屬規則陣列中。同時擴充語法支援，允許解析複雜的後綴約束參數，並引入 @ 符號定向定錨機制，可精確指定並比對緊鄰於目標左方或右方的特定詞彙。在前後文短語邏輯（PhraseLogic）的滑動視窗探索中，也新增「標點符號防火牆」機制。雙端皆內建標點字元阻斷映射（包含 。，！\n 等格式符號）。
  * 新版語法：*PhraseLogic = {"關鍵詞": "註解 替換目標 [左包含|!左排除] [右包含|!右排除] {視窗大小,標點穿越[0阻斷/1穿越],長度門檻}"}*
  * @ 比對緊鄰於目標左側或右側的特定詞彙

* **優化：C# P/Invoke 原生剪貼簿控制與 V8 局部變數快取 (C# P/Invoke Clipboard Fast Path & v8 Local Object Caching)**
C# 後端引擎全面引入 Windows API（user32.dll 與 kernel32.dll）底層控制，改用 Win32 原生記憶體指針拷貝方式讀寫資料。此舉繞過了傳統 .NET 較為臃腫且易受執行緒干擾的 Clipboard.GetText() 與 SetText() 類別，在多執行緒（Parallel）高並發頻繁讀寫時，提升記憶體映射大文字時的傳遞效率。此外，v8 端在主要處理迴圈前，將全域 COM 物件快取為區域變數，大幅減少在 Windows 巨集宿主環境下跨程序訪問全域屬性的尋址開銷，降低篩選模式和不規則 CSV 大規模操作時的延遲，在這兩種 v8 模式下速度可提升約 40%~50%。

* v0.43 轉換 1GB 文字檔的速度參考:
<img width="1299" height="56" alt="image" src="https://github.com/user-attachments/assets/216c8636-3fad-41cc-96e4-718cf920e0ce" />

<img width="1287" height="52" alt="image" src="https://github.com/user-attachments/assets/e2e9d7ac-ddb2-4571-8026-af24aa62adcf" />

<img width="1304" height="56" alt="image" src="https://github.com/user-attachments/assets/d936fa61-6d1d-4f3d-838a-a886fa81e37e" />

<img width="1302" height="54" alt="image" src="https://github.com/user-attachments/assets/393678ea-b24c-4580-b0bb-351309ccfe1f" />




## [v0.42] - 引擎底層重構：異構分組檢索與零分配記憶體管理 2026-06-14

* **優化：C# 引擎微型斷句隔離與並發排程 (Micro-Chunking & Concurrent Scheduling)**
架構重構：針對處理大型文字檔時的快取瓶頸，C# 引擎從原先均分大區塊的策略，改採「微型斷句隔離」，動態尋找換行符號或英數空白進行安全切斷。此舉大幅縮小了結巴分詞的動態規劃（DP）陣列需求，有效提升 CPU L1/L2 快取命中率。同時，配合 Parallel.For<TLocal> 執行緒狀態池化（ThreadState）與 MaxDegreeOfParallelism 併發約束，在運算中重複利用緩衝陣列與 StringBuilder，避免頻繁觸發大型物件堆積（LOH）的垃圾回收（GC），並改善長短區塊造成的執行緒閒置問題。

* **優化：v8 記憶體扁平化與全域零拷貝捷徑 (Memory Flattening & Zero-Copy Fast Path)**
底層升級：在 JavaScript (v8) 單執行緒環境中，為確保等價轉換且無邊界截斷風險，維持了全文字串的連續處理。針對迴圈內易產生大量物件的問題，將物件結構打平，全面改用預先宣告的 Float64Array 與 Int32Array（型別陣列）紀錄權重與路徑，免除微型物件配置所引發的 V8 垃圾回收延遲。此外，C# 與 v8 引擎同步引入了替換檢測旗標，若偵測到純英文、程式碼或未匹配詞彙的段落，系統會直接透過字串切片（Substring）取回原字串，省去多餘的緩衝區寫入與拼接開銷。

* **優化：PhraseLogic 規則樹形歸檔與指針級零分配 (Fast Phrase Rules & Introspective Scan)**
架構重構：為減少全規則遍歷造成的 $O(R \times N)$ 效能影響，新版重構詞彙語法邏輯引擎。在加載階段引入 FastPhraseRules 結構，將規則依首字元預分類歸檔並配合位元映射攔截，使執行期匹配複雜度降至接近 $O(1)$。同時移除 string.Substring 邏輯，改用自研的滑動視窗算法，在全域大字串的特定邊界內直接進行字元陣列比對，並改以 out 參數由外層主要迴圈 Append，消除詞彙邏輯介入時產生的微型 StringBuilder 與微觀記憶體分配（Micro-Allocation）。

* **優化：智慧型詞典優先權調配與一對多精確定向 (Intelligent Dictionary Priority & Directional One-to-Many)**
效能與權重調校：針對簡繁不同文本的底層特性，加入結巴大詞典（dict.txt.big）與小詞典（jieba.dict.utf8）的智慧優先權切換，簡轉繁時優先加載小詞典以提高核心命中率與效能，並具備自動遞補判定。此外，同步將權重控制面板分離為 ONE_TO_MANY_S2T 與 ONE_TO_MANY_T2S 個別字串，依當前 mode 定向指派目標計分表，使 HMM 未登錄詞預測的路由計算更加平穩快速。

* 註：本次更新後，最明顯的提升在於結巴分詞的效率。以 1GB 檔案來做繁簡轉換，在結巴分詞開啟的狀態下，可以在 8 秒左右完成。
  簡轉繁（S2T）之所以比繁轉簡（T2S）更快一些，是因為 S2T 可以只載入 jieba.dict.utf8，約 34 萬筆詞條來進行結巴分詞即可；而 T2S 則須使用涵蓋繁體字的 dict.txt.big 才能分詞，詞條數高達 58 萬筆，資料量差距近七成，處理開銷自然更大。
  <img width="1295" height="60" alt="image" src="https://github.com/user-attachments/assets/27b90f77-9364-443a-bbbf-27a94240d4f3" />
  <img width="1297" height="52" alt="image" src="https://github.com/user-attachments/assets/7fa6cf26-c0cd-4824-9ca5-ef6f67633117" />


* 各版本的執行速率參考下圖，整體呈現越新越快的趨勢。此圖由 AI 生成，格線位置未必精確。
<img width="1267" height="665" alt="image" src="https://github.com/user-attachments/assets/06559eaf-f1d3-4152-9aa3-92addb900217" />


## [v0.41] - 詞彙邏輯引擎與進階詞典格式 2026-06-02

* **新增：PhraseLogic 詞彙語法邏輯引擎 (PhraseLogic Engine)**
功能升級：因應 OpenCC 越來越多的候選詞，新版在語法辨識層面加入了全新的短語前後文邏輯判定（PhraseLogic），提升轉換的精準度。系統在初始化時，會預先將程式內的短語規則解析為前後文標籤（支援 `!排除詞` 或 `指定包含詞` 斷言），並透過新增的 `HasPhraseLogicStart` 快速 Bitset 進行開頭字元攔截與動態介入匹配。(與 ContextLogic 使用相同開關，預設為開啟)

  * 詞彙邏輯轉換測試: **文丑**，是汉末三国时代武将 ➡️ **文醜**，是漢末三國時代武將 | **文丑**、武丑 ➡️ **文丑**、武丑。

* **新增：進階詞典載入與異體字過濾 (Advanced Dictionary & Tofu-Risk Filter)**
字形與優化：配合 OpenCC 的新機制，納入 `TWVariantsPhrases.txt` 異體字詞組例外機制，使用 `[區塊 F]`，並支援外部詞典讀取；這部分與原有 `[區塊 E]字形修正例外清單`功能類似，但由於該詞典的 Key 格式為繁體，底層特別採用雙向反查技術，融合「原字形精確反查」與「降維查表」，在維持極速轉換的同時達到相同的轉換效果。另外，針對單字表也增加了 `# @tofu-risk:` 行級高效過濾，並引入 `CharactersExt` 豆腐字擴充開關（預設為開啟）；關閉時可在不支援罕見字的環境下，避免轉出「豆腐字（無法顯示的空白方塊）」的風險。

* **優化：真．零分配絕對定址與 4 步長快速跳躍 (Absolute Indexing & Fast 4-Step Skip)**
效能飛躍：消除多執行緒環境下的 `Substring` 字串複製開銷，讓所有執行緒直接共享全域大字串，全面改用 `fullInput[start + idx]` 的絕對定址比對，提高 CPU 緩存利用率（Cache Locality）並將多核心並發吞吐量（Throughput）直接拉高。此外，針對 HMM 與輸出抽取階段，全面引入了 4 步長區塊跳躍（Bitwise OR 快速判定），使迴圈內部判斷次數減少，提升轉換效率。

* **調整：配合 EmEditor 26.1.1 版本 UI 行為改變的捲動補償 (Scroll Compensation for EmEditor 26.1.1+)**
體驗優化：因應 EmEditor 26.1.1 之後，編輯器底層 UI 與捲軸行為的改變，JSEE 腳本進行了對應的架構適應。在程式開始前會先精確紀錄橫向與縱向滾動位置（`scrollX` / `scrollY`），並在轉換完成的收尾區塊中將畫面捲回原本的視野範圍，確保大檔轉換後視覺焦點不產生錯位。通訊協定也同步擴充為 11 段旗標參數，用以動態同步前端狀態。
<img width="1024" height="679" alt="image" src="https://github.com/user-attachments/assets/87a21329-89a9-4fcf-a326-a04f9686ee90" />


## [v0.40] - Turbo 模式與零分配零雜湊優化 2026-05-20

* **新增：實驗性 Turbo 效能模式與輸出列進度條 (Turbo Mode & OutputBar)**
效能升級：新增 Turbo_MODE，改由 EmEditor 原生 Copy() / Paste() 指令與 C# 剪貼簿進行高速資料交換，傳輸效能再提升 20%~30%；並配合內建指令維持換行符號相容性。針對大檔案，進度條也新增可以選擇切換至「輸出列（OutputBar）」顯示。(預設為關閉)

* **優化：零分配與零雜湊運算 —— 效能全面提升 (Zero-Allocation & Zero-Hash)**
核心引擎重構：Trie 樹節點直接注入 Vision/Context 標記，徹底消除雜湊表（HashSet）查詢開銷；HMM Viterbi 矩陣打平成一維陣列提升快取命中率，並引入 512 字節並行陣列池；同時建立 65536 字元 ToString() 快取陣列。斬斷垃圾回收（GC）與字串衍生碎片，大檔轉換效能再度提升。

* **調整：硬體算力調度與動態參數擴充 (High Priority & Dynamic Flags)**
系統資源優化：程式啟動即將進程提升為「高優先權（High Priority）」，並開啟 `/optimize+`  編譯優化；執行緒最大上限放寬至 14（核心數 - 2）。這次也增加了更多的擴充詞庫，所以將參數封裝擴充為 10 段，納入 isPhraseExp 擴充詞典動態開關，預設為開啟；其目的是為了「架構上保留 OpenCC 的中間標準層，應用上則朝繁體慣用語優化。」

* 註：本次更新後， 1GB 檔案，繁轉簡的時間，可以在 6 秒內完成。
  <img width="1547" height="60" alt="image" src="https://github.com/user-attachments/assets/134f7ddf-933b-4ab7-af49-780649916d7d" />


## [v0.39] - 65536 矩陣定址與雙引擎邏輯同步 2026-05-07
* **優化：HMM 運算加速 —— 65536 矩陣定址化 (Matrix Addressing)** HMM 運算重構：將 C# 與 JSEE 端的隱馬可夫模型機率查詢，由原本的雜湊表（Dictionary/Object）改為靜態二維陣列（C#: double[4, 65536]；JSEE: Float64Array）。此舉將 HMM 存取壓力降至 $O(1)$，大幅減少處理時的查找時間。並針對 ONE_TO_MANY_LIST 實施布林矩陣優化，消除在文字中的無效掃描。同樣在開啟結巴分詞的情況下，轉換速度比前一版本提升約 20~35%。

* **調整：混合優先權調度 (Hybrid Priority Scheduling)** 跨語言開銷極小化：以「Jieba 走 C# 優先，其餘走 JS 優先」的連接策略。將計算密集的 HMM/DP 任務交由具備多執行緒優勢的 EXE/DLL 處理，而將簡單取代與用戶詞典留在 JS 端本地執行。大幅提升小段文字使用結巴分詞 + HMM 時的轉換速度。

## [v0.38] - 結巴分詞顯示開關 2026-05-04
* **新增: 結巴分詞顯示開關 (使用 Caps Lock 作為實體開關)** 無需修改程式碼，即可在執行巨集時，通過實體按鍵動態決定是否開啟結巴分詞顯示模式。

* **遷移: 程式碼托管平台備援** 鑑於近期 GitHub 自動化審查機制的不穩定性，未來將以 [GitCode](https://gitcode.com/skyuns/EmEditor-OpenCC-Macro) 作為開發備援基地。

## [v0.37] - 結巴分詞與隱馬可夫模型 (HMM) 整合 2026-04-23
* **新增：整合「結巴分詞 (Jieba)」機率路徑運算**
    * 因應 OpenCC 1.3.0 增加實驗性 Jieba 分詞插件，本次巨集更新也引入 DAG 有向無環圖建構與動態規劃 (DP) 路由計算，將原本的 FMM 貪婪匹配升級為機率路徑搜索。配合「權重控制面板」實作詞頻分層加分與一對多歧義字調整機制（ONE_TO_MANY_LIST），藉此提升在複雜語義環境下的轉換精度。
    * 於結巴分詞運作過程中，實裝「真・視界邏輯」介入機制。此邏輯在機率路徑輸出階段進行動態修正，透過向後掃描定錨字詞、驗證強勢詞後綴並執行穩定性檢查（isStable Check），確保在自動分詞的基礎上，仍能透過精準的定錨導引修正轉換路徑。

* **新增：實作 HMM 隱馬可夫模型與 Viterbi 演算法**
    針對連續單字區塊採用自行編寫的 HMM 統計推斷邏輯與 Viterbi 演算法，用於識別字典未收錄的「未登錄詞 (OOV)」。當引擎偵測到潛在的新詞或人名時，會自動透過 HMM 模型進行統計推斷處理，進一步降低轉換錯誤的問題。

* **優化：動態效能調度與熱鍵行為自定義**
    根據結巴分詞的運算負荷，自動調整單次處理的塊大小 (ChunkSize) 與 C# 增壓門檻。新增 `Ctrl_Action` 參數，允許使用者自定義 Ctrl 鍵行為（切換 Jieba 狀態或模擬模式）。

* 註：本次更新之結巴分詞與隱馬可夫模型僅參考三個核心詞典檔案，旨在模擬 OpenCC 1.3.0 轉換效果，並搭配語意邏輯 (Context Logic) 解決歧義字轉換問題。因屬自定義實作版本，結果與 OpenCC 原生環境版本會有所差異。
  目前運作效果以簡轉繁 (S2T) 比較出色，現階段以《圍城》(weicheng.utf8) 進行測試比對，在語意精準度上確實有更好的表現。

## [v0.36] - C# 原生並行化與外部詞典支援 2026-04-18
* **優化：執行緒分段邏輯全量移交 C# (C# Internal Segmentation)**
    原本由 BoostCVT.jsee (JScript) 執行的多執行緒切分邏輯。現在將大規模文字直接分塊傳遞後，由 C# 引擎在記憶體中進行原生層級的處理。由於擺脫了 JScript 處理大型字串切片（Slice）的效能瓶頸，多核心併行處理的效率再次獲得提升。
  
* **新增：雙引擎正式支援「外部辭典」**
    正式實裝 `Use_ExternalDict` 全域開關，預設為關閉；當開啟後 (True)，支援詞典外部更新。BoostCVT.jsee 中介腳本與 EXE/DLL(C#) 增壓引擎更新後，都已具備讀取外部 .txt 檔案的能力，將會掃描 dictionary 資料夾下的 *.txt，讓詞典更新不再一定要編輯腳本的內建詞庫。
  
* **優化**：更新 OpenCC 詞庫至 2026-04-17。微調語法邏輯、視界邏輯。

## [v0.35] - 雙引擎無段自動變速系統 (Dual-Engine CVT) 2026-04-15

* **新增：全線導入「自動變速」機制 (Continuously Variable Transmission)**

  * 本次更新賦予了 CVT 雙重定義：它既是 **Continuously Variable Transmission（無段變速箱）**，實現了處理範圍的動態縮放；也是大規模文字的 **Converter（轉換器）**。
  * 這套機制在新的 **BoostCVT (C# 增壓引擎)** 與原有 **V8 引擎** 中同步實裝，具備即時偵測「選取字元數」並**自動降檔 / 升檔**調整步進值 (Step) 的能力，解決大規模文字轉換中因資料密度不均導致的記憶體溢位 (OOM) 與當機風險。(需 EmEditor v26.1+)
  * **相容性說明**
    - 本次動態變速功能之核心需依賴 EmEditor v26.1+ 新提供的 `TextLength` 屬性。對於舊版環境 (v26.0.3 以下)，系統將自動改為「階梯式自動分段」模式運作。
    - 目前實測 6GB 檔案轉換也可正常運作，所以預設單一選取範圍上限增加為 2,000 萬行，選取文字上限增加為 20 億字元 (約 4GB)。 **使用者仍可視軟硬體環境，自行調高或限制數值。**
* **優化**：更新 STPhrases.txt、TWPhrases.txt、TWPhrasesRev.txt 詞庫至 2026-04-14。

## [v0.34] - 原生並行加速與雙模式架構 (BoostCVT Engine) 2026-04-13
* **新增：導入多執行緒並行運算支援 (Native Multi-threading)**
    底層 C# 核心升級支援並行化處理架構（Parallel Processing），在處理大規模文字塊時自動調度 CPU 多核心效能。透過演算法並行化，在高負載轉換場景中可再壓榨出額外 10%~20% 的運算提速。
* **新增：BoostCVT EXE 執行模式支援**
    將加速組件統一名稱為 BoostCVT，這套高效能混合動力系統，除了原本的 DLL 庫模式保留外，正式導入原生執行檔 BoostCVT.exe，EXE 模式由系統直接啟動，減少 PowerShell 初始化與 .NET 反射載入時間。
    JSEE 也改採「EXE 優先、DLL 備援」策略。使用者可依安全性需求或硬體環境自由選擇部署方式，若均無加速組件，系統將無損退回純腳本模式。

## [v0.33] - 極限效能增壓引擎 (C# DLL Hybrid) 2026-04-12
* **新增：導入 C# DLL 效能增壓引擎 (Dll Convert Integration)**
  引入由 C# 撰寫的底層處理元件 `DllConvert.dll`，**並使用 PowerShell 進行跨環境動態呼叫與執行**。透過智慧分流門檻，當選取文字超過 30MB 時，系統將自動啟動增壓模式，利用編譯式語言的靜態記憶體管理優勢，徹底免除 V8 引擎在處理 GB 級檔案時的垃圾回收 (GC) 停頓，轉換速度提升約 20%~40%。這是一個選用組件，並非執行巨集的必要條件。
* **優化**：更新 STPhrases.txt 詞庫至 2026-04-12。

## [v0.32] - 系統相容性修正與邏輯更新 2026-04-08
* **修正**：解除 ChatAI 插件依賴限制 (ChatAI Plugin Dependency Fix)。
  修復了在未安裝 ChatAI 插件的 EmEditor 環境下執行巨集時，可能會觸發錯誤或導致腳本中斷的問題，確保轉換引擎能完全獨立且穩定地運作。
* **優化**：微調語法邏輯 (Context Logic Fine-tuning)。
  微調邏輯順序與規則，減少不必要的運算開銷，使整體轉換速度成功加快約 0.2 秒。

## [v0.31] - 核心字典分流與執行效能 2026-04-03
* **優化**：邏輯詞庫空間解耦 (Dictionary Decoupling)。
持續更新語意邏輯的同時，也將「簡轉繁」與「繁轉簡」的邏輯詞庫進行物理分流。轉換時僅載入必要方向之字典，節省內存佔用，同時確保雙向轉換之底層核心算法保持相同架構。

* **優化**：ASCII 跳過機制 (Fast-Skip)。
針對底層掃描邏輯進行微調，實作「零成本預檢測」。當指針遇上 ASCII 字元（如 A-Z、0-9、半角空白及常用標點）時，直接跳過 FMM 匹配與 Context Logic 判定。

## [v0.30] - 視界邏輯引擎導入 2026-03-27
* **新增**：簡轉繁 實裝「視界邏輯 (Vision Logic)」轉換引擎，以 6-grid (六格) 深度探測機制與二層穩定性驗證。透過🔭「視界定錨」主動往後方掃描語意脈絡，強化判定詞組邊界。並以「視界護盾」與「三階語法辨析」實作長詞豁免機制與偏移判定。
  
  * 轉換流程：1. 讀取主字典映射 -> 2. 封裝 Trie 字典樹 -> 3. 視界邏輯 (Vision Logic) 4. 動態分段執行 FMM 匹配 -> 5. 語意邏輯 (Context Logic)
  * 視界測試：我在餐厅上面，要求快点上面包，桌子上面很脏，所以桌子上面包覆着桌巾，我吃着桌子上面包，看着下面条文，等着厨师下面条。
  * 參考結果：我在餐廳上面，要求快點上麵包，桌子上面很髒，所以桌子上面包覆著桌巾，我吃著桌子上麵包，看著下面條文，等著廚師下麵條。
    
* **優化**：配合 OpenCC 更新 STPhrases.txt 與 TSPhrases.txt 詞庫。持續強化語法邏輯，並全面改採 Set 化 $O(1)$ 檢索架構。
  ![視界邏輯](./images/Vision.png)

## [v0.29] - 精準選取範圍 2026-03-26
* **優化**：實作「動態座標捕捉」機制。解決 UTF-16 代理對 (Surrogate Pairs) 字元（如 𰾄 ⇄ 鋂）或長度不等寬詞彙（如 U盤 ⇄ 隨身碟）用語轉換後，選取的反白範圍發生偏移或「多吃字」的問題。
* **優化**：持續強化語法邏輯。

## [v0.28] - 視覺化進度條與詞庫更新 2026-03-25
* **新增**：導入簡易的「動態長高進度條」。採用 ▁▃▅▇ 四階高度符號實作次像素級 (Sub-pixel) 補間動畫，讓 GB 級大型文字檔案在處理過程中的視覺回饋更為直覺。
* **優化**：更新 STPhrases.txt 詞庫並持續強化語法邏輯之雙關語境辨識精度。
  * 例如處理 12% 時，EmEditor 視窗會顯示：

     ⏳ 繁轉簡 資料處理中，請稍候...  
     ▇▇▃▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁▁ 12%  

## [v0.27] - 主從式彙整架構與效能校準 2026-03-24
* **優化**：核心轉換函式導入 「主從式彙整架構 (Master-Join Pattern)」。透過二階段字串彙整技術，減輕 V8 引擎在處理巨量陣列（3,600+ 萬次取代）時的記憶體索引壓力以提升速度，成功補回了導入「語法邏輯引擎」後產生的約 1 秒運算開銷，甚至更快。
* **優化**：持續優化語義辨識與詞庫權重校準，強化特定語境下的轉換精度，並擴展語法邏輯引擎的詞彙處理。

## [v0.26] - Web 轉換引擎與繁簡雙向語意 2026-03-21
* **新增**：推出跨平台免安裝的「Web 轉換引擎 (index.html)」，可直接於瀏覽器中簡易模擬 EmEditor 環境下的核心轉換邏輯效果，並支援即時的線上語系切換與翻譯比對。
* **增強**：繁轉簡 (T2S) 模式全面導入「語法邏輯引擎 (Context Logic)」，將歧義字重新定錨，並完整支援台灣字形的反向修正 (TWVariants Reversal)。
  * 語法測試：這邊住著名聲響亮的他合著眼，旁邊擺著名錶，心想：合著你這編著者打著名號、編著故事招搖撞騙的著作，是跟我合著的啊？
  * 參考結果：这边住着名声响亮的他合着眼，旁边摆着名表，心想：合着你这编著者打着名号、编着故事招摇撞骗的著作，是跟我合著的啊？

## [v0.25] - 語法邏輯引擎 2026-03-17
* **新增**：實裝輕量級「語法邏輯引擎 (ContextLogic)」與「雙關名單」機制，更精確判定「后/里/發/製」等 48 組常用歧義字語境，導入雙向（前綴/後綴）甚至三段式語意判定，提升特定詞彙的轉換準確度。
  * 語法測試：你别着恼，这只怪他乱发脾气，先回厂部办公室，用那陶瓷制的杯子，冲点咖啡搭配一个中式面包。
  * 參考結果：你別著惱，這只怪他亂發脾氣，先回廠部辦公室，用那陶瓷製的杯子，沖點咖啡搭配一個中式麵包。

## [v0.24] - 鍵盤熱鍵功能與比對視覺化 2026-03-14
* **新增**：實裝按住 Ctrl 鍵並點擊「巨集按鈕」即可觸發模擬比對模式，將轉換結果輸出至 WebBar 並彩色標記與線上翻譯比對之差異處。
* **新增**：目前簡轉繁預設使用台灣字形，實裝按住 [Alt] 即忽略台灣字形轉換及 [Shift] 啟動純淨模式，強制回歸最接近標準 OpenCC 之詞庫與單字匹配。
![模擬模式](./images/S2TE.png)

## [v0.23] - WebView 模擬比對 2026-03-13
* **新增**：正式實裝在 EmEditor 內建之網頁瀏覽器 (WebBar Object) 進行比對模式，使用者可透過 UI 界面直觀對照巨集和線上翻譯的繁簡轉換結果差異（預設為停用狀態）。

## [v0.22] - 效能與核心整合
* **新增**：特別感謝 EmEditor 作者 **江村 豊 (Yutaka Emura) 先生** 大力支援本巨集開發，特別於 v26.1 preview 1 (26.0.901) – March 11, 2026 起根據開發需求新增了 **TextLength** 屬性。此功能可快速檢測選取範圍大小，避免因 JavaScript 記憶體問題導致的當機風險。
* **優化**：將「**模擬比對引擎**」整合至主程式碼內，統一代碼架構以便於後續開發與維護。(模擬比對引擎 尚未釋出)

## [v0.21] - CSV 混合轉換與安全機制
* **優化**：導入 **CSV 智能處理系統**，系統將自動偵測不規則 CSV 檔案的複雜度並啟動三種處理模式：
  * **CSV 精確模式 (Absolute Defense Mode)**：針對包含儲存格內換行的複雜 CSV，啟動精確的逐格轉換，確保轉換正確。
  * **CSV 混合模式 (Hybrid Mode)**：針對包含不規則 CSV 儲存格的選取區，自動平衡速度與精確度。
  * **CSV 批次模式 (Bulk Mode)**：針對結構規整的 CSV 執行快速批次轉換，發揮最高的轉碼效率。

## [v0.20] - V8 引擎最佳化
* **優化**：導入「**字典樹 V8 最佳化引擎**」，改用 `charCodeAt` 與 `rootNodes` 首字快取陣列，徹底消除數千萬次字串物件分配開銷，大幅提升大數據處理效率。實測大檔案繁簡轉換 (3,000萬+ 處取代) 速度提升約 **15%~25%**。

## [v0.19] - 大數據穩定性與例外防火牆
* **新增**：區塊 E「**字形修正例外名單**」，建立優先權防火牆，保護『純喫茶』等品牌用字免遭單字規則誤轉，避免直接套用 S2TWP 模式所產生的過度轉換副作用。
* **優化**：採用「**延遲讀取**」技術偵測選取範圍，在 TextLength 可用之前，避免巨型檔案在選取時導致的記憶體溢位問題。

## [v0.18] - 精確填入與工具列同步
* **新增**：不規則 CSV 區域也能採用「**精確填入**」方式進行轉換，確保殘缺欄位轉換不位移。
* **支援**：CSV 模式上方「**儲存格編輯列**」可局部選取轉換，並自動恢復焦點與反白。

## [v0.17] - CSV 儲存格轉換
* **支援**：在 EmEditor 原生 CSV 模式下，能選取儲存格之後進行繁簡轉換。
* **防錯**：自動偵測並攔截超大型不規則欄位選取，避免資料推擠錯誤。

## [v0.16] - 萬用核心
* **重構**：提取出高度模組化的「萬用核心 (Universal Core)」，將五大分支代碼大一統。
* **文件**：更新專案文件標頭與聲明。

## [v0.15] - Undo 一次性復原
* **優化**：套用 EmEditor 原生 `CombineHistory` 屬性，取代舊有迴圈，實現「單鍵 Ctrl+Z」的一次性完美復原。

## [v0.14] - 垂直選取支援
* **修復**：突破底層座標運算盲區，精準支援 Alt 垂直區塊選取 (Box Mode)，徹底防止轉換範圍溢出至整行。

## [v0.13] - 建立系統防線
* **安全**：設立 1500 萬總行數的安全極限。
* **安全**：新增「單行大於 50MB」的巨型資料區塊攔截機制，避免極端檔案導致記憶體溢出崩潰。

## [v0.12] - 清除剪貼簿
* **效能**：加入轉換過程中的記憶體釋放機制，避免殘留龐大的暫存資料拖慢系統效能。

## [v0.11] - 篩選模式多段選取
* **功能**：攻克複雜的編輯器 UI 狀態，完美支援含有隱藏行的篩選模式 (Filter Mode)。
* **功能**：支援按住 Ctrl 進行的多段不連續選取轉換。

## [v0.10] - 擴充版分支
* **功能**：建立 `S2TE`、`TW2SP`、`S2TWP` 擴充分支。
* **詞庫**：引入包含 20,000+ 條非官方自訂覆寫的用語詞庫，滿足特定專業需求。

## [v0.09] - icon 導入
* **介面**：為巨集配置專屬的介面圖示 (`#icon`)，提升工具列按鈕的專業度與視覺識別性。

## [v0.08] - 進度顯示
* **介面**：加入轉換時的百分比進度提示，讓使用者在長時間運行時擁有明確的視覺反饋。

## [v0.07] - 導入切塊處理
* **核心**：研發「動態分段切塊 (Chunking)」機制，分批消化龐大資料，穩定超大檔 (4GB+) 轉換的可靠性。

## [v0.06] - 避免編輯器假死
* **效能**：優化 V8 引擎執行緒負載與介面重繪機制 (`Redraw`)，有效避免處理海量文字時系統無回應。

## [v0.05] - 導入字典樹
* **核心**：徹底捨棄低效比對，全面導入「Trie 字典樹 (Trie Tree)」，大幅提升龐大詞庫的檢索速度。

## [v0.04] - 大檔案處理
* **優化**：針對巨型檔案進行初步的記憶體與迴圈架構調整，挑戰軟體極限。

## [v0.03] - 正則處理
* **優化**：導入正則表達式 (Regex) 處理特定文字邊界與特徵，增強字串捕捉精準度。

## [v0.02] - FMM 正向最大匹配
* **核心**：實作 FMM 演算法，解決長詞優先與上下文「一對多」的字詞歧義問題。

## [v0.01] - C++ 加速取代
* **測試**：嘗試探求底層機制加速字串取代，尋求突破原生腳本的效能瓶頸。

## [v0.00] - 初始版
* **建立**：確立專案起點，建立基於 OpenCC 詞庫的基本繁簡字串替換雛形。
