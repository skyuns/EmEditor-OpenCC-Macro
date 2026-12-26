// Project: OpenCC for EmEditor Macro v0.46.2 BoostCVT (Performance Optimized)
// Author: skyuns (https://github.com/skyuns/EmEditor-OpenCC-Macro 備援: https://gitcode.com/skyuns/EmEditor-OpenCC-Macro)
// Purpose: 多執行緒高速繁簡轉換 BoostCVT 增壓引擎，專為處理 EmEditor 大規模文字設計，支援結巴分詞、語法邏輯與動態詞典載入。
// Note: BoostCVT 加速組件為選配項目，僅在大規模文字且組件存在時啟動。使用者可視需求自由部署，只需 EXE 或 DLL 其中一種即可；使用時須經由 .jsee 腳本驅動，不支援獨立運作。
// EXE 編譯指令 : C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /optimize+ /t:exe /r:System.dll /r:System.Windows.Forms.dll /r:System.Core.dll /out:BoostCVT.exe BoostCVT.cs
// DLL 編譯指令 : C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe /optimize+ /t:library /r:System.dll /r:System.Windows.Forms.dll /r:System.Core.dll /out:BoostCVT.dll BoostCVT.cs

using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System.Reflection;
using Microsoft.CSharp;
using System.CodeDom.Compiler;
using System.Diagnostics;
using System.Threading;
using System.Runtime.InteropServices;

[assembly: AssemblyTitle("BoostCVT Engine")]
[assembly: AssemblyDescription("High-performance Text Converter for EmEditor")]
[assembly: AssemblyCompany("skyuns")]
[assembly: AssemblyProduct("BoostCVT")]
[assembly: AssemblyCopyright("Copyright © 2026 skyuns (天匀). All rights reserved.")]
[assembly: AssemblyVersion("0.46.2.0")]
[assembly: AssemblyFileVersion("0.46.2.0")]

namespace MyTools {
    public class TextProcessor {

        static int[] FastReplaceBmpMap;
        static int[] FastReplaceP2Map;
        static bool FastReplaceMapReady = false;

        // NFC 正規化生成的對齊字串
        static readonly string RawBmpHex = "8C48,66F4,8ECA,8CC8,6ED1,4E32,53E5,9F9C,9F9C,5951,91D1,5587,5948,61F6,7669,7F85,863F,87BA,88F8,908F,6A02,6D1B,70D9,73DE,843D,916A,99F1,4E82,5375,6B04,721B,862D,9E1E,5D50,6FEB,85CD,8964,62C9,81D8,881F,5ECA,6717,6D6A,72FC,90CE,4F86,51B7,52DE,64C4,6AD3,7210,76E7,8001,8606,865C,8DEF,9732,9B6F,9DFA,788C,797F,7DA0,83C9,9304,9E7F,8AD6,58DF,5F04,7C60,807E,7262,78CA,8CC2,96F7,58D8,5C62,6A13,6DDA,6F0F,7D2F,7E37,964B,52D2,808B,51DC,51CC,7A1C,7DBE,83F1,9675,8B80,62CF,6A02,8AFE,4E39,5BE7,6012,7387,7570,5317,78FB,4FBF,5FA9,4E0D,6CCC,6578,7D22,53C3,585E,7701,8449,8AAA,6BBA,8FB0,6C88,62FE,82E5,63A0,7565,4EAE,5169,51C9,6881,7CE7,826F,8AD2,91CF,52F5,5442,5973,5EEC,65C5,6FFE,792A,95AD,9A6A,9E97,9ECE,529B,66C6,6B77,8F62,5E74,6190,6200,649A,6F23,7149,7489,79CA,7DF4,806F,8F26,84EE,9023,934A,5217,52A3,54BD,70C8,88C2,8AAA,5EC9,5FF5,637B,6BAE,7C3E,7375,4EE4,56F9,5BE7,5DBA,601C,73B2,7469,7F9A,8046,9234,96F6,9748,9818,4F8B,79AE,91B4,96B8,60E1,4E86,50DA,5BEE,5C3F,6599,6A02,71CE,7642,84FC,907C,9F8D,6688,962E,5289,677B,67F3,6D41,6E9C,7409,7559,786B,7D10,985E,516D,622E,9678,502B,5D19,6DEA,8F2A,5F8B,6144,6817,7387,9686,5229,540F,5C65,6613,674E,68A8,6CE5,7406,75E2,7F79,88CF,88E1,91CC,96E2,533F,6EBA,541D,71D0,7498,85FA,96A3,9C57,9E9F,6797,6DCB,81E8,7ACB,7B20,7C92,72C0,7099,8B58,4EC0,8336,523A,5207,5EA6,62D3,7CD6,5B85,6D1E,66B4,8F3B,884C,964D,898B,5ED3,5140,55C0,0000,0000,585A,0000,6674,0000,0000,51DE,732A,76CA,793C,795E,7965,798F,9756,7CBE,7FBD,0000,8612,0000,8AF8,0000,0000,9038,90FD,0000,0000,0000,98EF,98FC,9928,9DB4,90DE,96B7,4FAE,50E7,514D,52C9,52E4,5351,559D,5606,5668,5840,58A8,5C64,5C6E,6094,6168,618E,61F2,654F,65E2,6691,6885,6D77,6E1A,6F22,716E,722B,7422,7891,793E,7949,7948,7950,7956,795D,798D,798E,7A40,7A81,7BC0,7DF4,7E09,7E41,7F72,8005,81ED,8279,8279,8457,8910,8996,8B01,8B39,8CD3,8D08,8FB6,9038,96E3,97FF,983B,6075,242EE,8218,0000,0000,4E26,51B5,5168,4F80,5145,5180,52C7,52FA,559D,5555,5599,55E2,585A,58B3,5944,5954,5A62,5B28,5ED2,5ED9,5F69,5FAD,60D8,614E,6108,618E,6160,61F2,6234,63C4,641C,6452,6556,6674,6717,671B,6756,6B79,6BBA,6D41,6EDB,6ECB,6F22,701E,716E,77A7,7235,72AF,732A,7471,7506,753B,761D,761F,76CA,76DB,76F4,774A,7740,78CC,7AB1,7BC0,7C7B,7D5B,7DF4,7F3E,8005,8352,83EF,8779,8941,8986,8996,8ABF,8AF8,8ACB,8B01,8AFE,8AED,8B39,8B8A,8D08,8F38,9072,9199,9276,967C,96E3,9756,97DB,97FF,980B,983B,9B12,9F9C,2284A,22844,233D5,3B9D,4018,4039,25249,25CD0,27ED3,9F43,9F8E";
        static readonly string RawP2Hex = "4E3D,4E38,4E41,20122,4F60,4FAE,4FBB,5002,507A,5099,50E7,50CF,349E,2063A,514D,5154,5164,5177,2051C,34B9,5167,518D,2054B,5197,51A4,4ECC,51AC,51B5,291DF,51F5,5203,34DF,523B,5246,5272,5277,3515,52C7,52C9,52E4,52FA,5305,5306,5317,5349,5351,535A,5373,537D,537F,537F,537F,20A2C,7070,53CA,53DF,20B63,53EB,53F1,5406,549E,5438,5448,5468,54A2,54F6,5510,5553,5563,5584,5584,5599,55AB,55B3,55C2,5716,5606,5717,5651,5674,5207,58EE,57CE,57F4,580D,578B,5832,5831,58AC,214E4,58F2,58F7,5906,591A,5922,5962,216A8,216EA,59EC,5A1B,5A27,59D8,5A66,36EE,36FC,5B08,5B3E,5B3E,219C8,5BC3,5BD8,5BE7,5BF3,21B18,5BFF,5C06,5F53,5C22,3781,5C60,5C6E,5CC0,5C8D,21DE4,5D43,21DE6,5D6E,5D6B,5D7C,5DE1,5DE2,382F,5DFD,5E28,5E3D,5E69,3862,22183,387C,5EB0,5EB3,5EB6,5ECA,2A392,5EFE,22331,22331,8201,5F22,5F22,38C7,232B8,261DA,5F62,5F6B,38E3,5F9A,5FCD,5FD7,5FF9,6081,393A,391C,6094,226D4,60C7,6148,614C,614E,614C,617A,618E,61B2,61A4,61AF,61DE,61F2,61F6,6210,621B,625D,62B1,62D4,6350,22B0C,633D,62FC,6368,6383,63E4,22BF1,6422,63C5,63A9,3A2E,6469,647E,649D,6477,3A6C,654F,656C,2300A,65E3,66F8,6649,3B19,6691,3B08,3AE4,5192,5195,6700,669C,80AD,43D9,6717,671B,6721,675E,6753,233C3,3B49,67FA,6785,6852,6885,2346D,688E,681F,6914,3B9D,6942,69A3,69EA,6AA8,236A3,6ADB,3C18,6B21,238A7,6B54,3C4E,6B72,6B9F,6BBA,6BBB,23A8D,21D0B,23AFA,6C4E,23CBC,6CBF,6CCD,6C67,6D16,6D3E,6D77,6D41,6D69,6D78,6D85,23D1E,6D34,6E2F,6E6E,3D33,6ECB,6EC7,23ED1,6DF9,6F6E,23F5E,23F8E,6FC6,7039,701E,701B,3D96,704A,707D,7077,70AD,20525,7145,24263,719C,243AB,7228,7235,7250,24608,7280,7295,24735,24814,737A,738B,3EAC,73A5,3EB8,3EB8,7447,745C,7471,7485,74CA,3F1B,7524,24C36,753E,24C92,7570,2219F,7610,24FA1,24FB8,25044,3FFC,4008,76F4,250F3,250F2,25119,25133,771E,771F,771F,774A,4039,778B,4046,4096,2541D,784E,788C,78CC,40E3,25626,7956,2569A,256C5,798F,79EB,412F,7A40,7A4A,7A4F,2597C,25AA7,25AA7,7AEE,4202,25BAB,7BC6,7BC9,4227,25C80,7CD2,42A0,7CE8,7CE3,7D00,25F86,7D63,4301,7DC7,7E02,7E45,4334,26228,26247,4359,262D9,7F7A,2633E,7F95,7FFA,8005,264DA,26523,8060,265A8,8070,2335F,43D5,80B2,8103,440B,813E,5AB5,267A7,267B5,23393,2339C,8201,8204,8F9E,446B,8291,828B,829D,52B3,82B1,82B3,82BD,82E6,26B3C,82E5,831D,8363,83AD,8323,83BD,83E7,8457,8353,83CA,83CC,83DC,26C36,26D6B,26CD5,452B,84F1,84F3,8516,273CA,8564,26F2C,455D,4561,26FB1,270D2,456B,8650,865C,8667,8669,86A9,8688,870E,86E2,8779,8728,876B,8786,45D7,87E1,8801,45F9,8860,8863,27667,88D7,88DE,4635,88FA,34BB,278AE,27966,46BE,46C7,8AA0,8AED,8B8A,8C55,27CA8,8CAB,8CC1,8D1B,8D77,27F2F,20804,8DCB,8DBC,8DF0,208DE,8ED4,8F38,285D2,285ED,9094,90F1,9111,2872E,911B,9238,92D7,92D8,927C,93F9,9415,28BFA,958B,4995,95B7,28D77,49E6,96C3,5DB2,9723,29145,2921A,4A6E,4A76,97E0,2940A,4AB2,29496,980B,980B,9829,295B6,98E2,4B33,9929,99A7,99C2,99FE,4BCE,29B30,9B12,9C40,9CFD,4CCE,4CED,9D67,2A0CE,4CF8,2A105,2A20E,2A291,9EBB,4D56,9EF9,9EFE,9F05,9F0F,9F16,9F3B,2A600";

        static void InitializeReplaceMap() {
            if (FastReplaceMapReady) return;

            // 解析 BMP 平面資料 (從 0xF900 開始)
            string[] bmpItems = RawBmpHex.Split(',');
            FastReplaceBmpMap = new int[bmpItems.Length];
            for (int i = 0; i < bmpItems.Length; i++) {
                string item = bmpItems[i];
                if (item == "0000" || string.IsNullOrEmpty(item)) continue;
                int targetCodePoint = System.Convert.ToInt32(item, 16);
                FastReplaceBmpMap[i] = targetCodePoint;
            }

            // 解析 Plane 2 平面資料 (從 0x2F800 開始)
            string[] p2Items = RawP2Hex.Split(',');
            FastReplaceP2Map = new int[p2Items.Length];
            for (int i = 0; i < p2Items.Length; i++) {
                string item = p2Items[i];
                if (item == "0000" || string.IsNullOrEmpty(item)) continue;
                int targetCodePoint = System.Convert.ToInt32(item, 16);
                FastReplaceP2Map[i] = targetCodePoint;
            }

            FastReplaceMapReady = true;
        }

        static int GetFastReplacement(int codePoint) {
            int index;
            if (codePoint >= 0xF900 && codePoint < 0xF900 + FastReplaceBmpMap.Length) {
                index = codePoint - 0xF900;
                return FastReplaceBmpMap[index];
            }
            if (codePoint >= 0x2F800 && codePoint < 0x2F800 + FastReplaceP2Map.Length) {
                index = codePoint - 0x2F800;
                return FastReplaceP2Map[index];
            }
            return 0;
        }

        [DllImport("user32.dll", SetLastError = true)]
        static extern bool OpenClipboard(IntPtr hWndNewOwner);
        [DllImport("user32.dll")]
        static extern bool CloseClipboard();
        [DllImport("user32.dll")]
        static extern IntPtr GetClipboardData(uint uFormat);
        [DllImport("user32.dll")]
        static extern IntPtr SetClipboardData(uint uFormat, IntPtr hMem);
        [DllImport("user32.dll")]
        static extern bool EmptyClipboard();
        [DllImport("kernel32.dll")]
        static extern IntPtr GlobalLock(IntPtr hMem);
        [DllImport("kernel32.dll")]
        static extern bool GlobalUnlock(IntPtr hMem);
        [DllImport("kernel32.dll")]
        static extern IntPtr GlobalAlloc(uint uFlags, UIntPtr dwBytes);
        [DllImport("kernel32.dll")]
        static extern IntPtr GlobalFree(IntPtr hMem);
        [DllImport("kernel32.dll")]
        static extern UIntPtr GlobalSize(IntPtr hMem);

        [DllImport("kernel32.dll", EntryPoint = "RtlMoveMemory")]
        static extern void CopyMemory(IntPtr destination, IntPtr source, UIntPtr length);

        [DllImport("msvcrt.dll", CallingConvention = CallingConvention.Cdecl)]
        static extern UIntPtr wcsnlen(IntPtr str, UIntPtr maxCount);

        const uint CF_UNICODETEXT = 13;
        const uint GMEM_MOVEABLE = 0x0002;

        static bool OpenClipboardWithRetry() {
            for (int attempt = 0; attempt < 12; attempt++) {
                if (OpenClipboard(IntPtr.Zero)) return true;
                Thread.Sleep(5);
            }
            return false;
        }

        static long FindNullTerminatorParallel(IntPtr pointer, long maxChars, int threadCount) {
            if (maxChars <= 0) return 0;
            if (maxChars <= 131072 || threadCount <= 1) {
                return (long)wcsnlen(pointer, new UIntPtr((ulong)maxChars)).ToUInt64();
            }

            int parts = Math.Min(threadCount, 16);
            if (parts < 2) parts = 2;
            long baseAddr = pointer.ToInt64();
            long sliceSize = (maxChars + parts - 1) / parts;
            sliceSize = ((sliceSize + 2047) / 2048) * 2048;
            int actualParts = (int)((maxChars + sliceSize - 1) / sliceSize);
            long[] foundPositions = new long[actualParts];
            for (int i = 0; i < actualParts; i++) foundPositions[i] = -1;

            System.Threading.Tasks.ParallelOptions opts = new System.Threading.Tasks.ParallelOptions {
                MaxDegreeOfParallelism = parts
            };

            System.Threading.Tasks.Parallel.For(0, actualParts, opts, (int p) => {
                long start = (long)p * sliceSize;
                long count = Math.Min(sliceSize, maxChars - start);
                if (count <= 0) return;
                long found = (long)wcsnlen(new IntPtr(baseAddr + start * 2L), new UIntPtr((ulong)count)).ToUInt64();
                if (found < count) {
                    foundPositions[p] = start + found;
                }
            });

            for (int i = 0; i < actualParts; i++) {
                if (foundPositions[i] >= 0) return foundPositions[i];
            }
            return maxChars;
        }

        static void CopyNativeToCharsParallel(IntPtr sourceBase, char[] dest, int totalLen, int threadCount) {
            if (totalLen <= 0) return;
            GCHandle pinnedDest = default(GCHandle);
            try {
                pinnedDest = GCHandle.Alloc(dest, GCHandleType.Pinned);
                IntPtr destBase = pinnedDest.AddrOfPinnedObject();
                if (totalLen < 262144 || threadCount <= 1) {
                    CopyMemory(destBase, sourceBase, new UIntPtr((ulong)totalLen * 2UL));
                    return;
                }

                int parts = Math.Min(threadCount, 16);
                long srcAddr = sourceBase.ToInt64();
                long dstAddr = destBase.ToInt64();
                long sliceSize = ((long)totalLen + parts - 1) / parts;
                sliceSize = ((sliceSize + 2047) / 2048) * 2048;
                int actualParts = (int)(((long)totalLen + sliceSize - 1) / sliceSize);

                System.Threading.Tasks.ParallelOptions opts = new System.Threading.Tasks.ParallelOptions {
                    MaxDegreeOfParallelism = parts
                };

                System.Threading.Tasks.Parallel.For(0, actualParts, opts, (int p) => {
                    long start = (long)p * sliceSize;
                    long count = Math.Min(sliceSize, (long)totalLen - start);
                    if (count <= 0) return;
                    CopyMemory(
                        new IntPtr(dstAddr + start * 2L),
                        new IntPtr(srcAddr + start * 2L),
                        new UIntPtr((ulong)count * 2UL));
                });
            } finally {
                if (pinnedDest.IsAllocated) pinnedDest.Free();
            }
        }

        static char[] NativeGetClipboardChars(int threadCount, out int totalLen) {
            totalLen = 0;
            if (!OpenClipboardWithRetry()) return null;
            IntPtr handle = IntPtr.Zero;
            IntPtr pointer = IntPtr.Zero;
            try {
                handle = GetClipboardData(CF_UNICODETEXT);
                if (handle == IntPtr.Zero) return null;
                pointer = GlobalLock(handle);
                if (pointer == IntPtr.Zero) return null;

                long len = -1;
                try {
                    ulong byteSize = GlobalSize(handle).ToUInt64();
                    long maxChars = (long)(byteSize >> 1);
                    if (maxChars > 0) {
                        len = FindNullTerminatorParallel(pointer, maxChars, threadCount);
                    }
                } catch {
                    len = -1;
                }

                if (len < 0) {
                    string fallback = Marshal.PtrToStringUni(pointer);
                    if (string.IsNullOrEmpty(fallback)) return null;
                    totalLen = fallback.Length;
                    return fallback.ToCharArray();
                }

                if (len == 0 || len > int.MaxValue) return null;
                totalLen = (int)len;
                char[] buffer = new char[totalLen];
                CopyNativeToCharsParallel(pointer, buffer, totalLen, threadCount);
                return buffer;
            } finally {
                if (pointer != IntPtr.Zero && handle != IntPtr.Zero) GlobalUnlock(handle);
                CloseClipboard();
            }
        }

        static void NativeSetClipboardText(string text) {
            if (text == null) return;
            if (!OpenClipboardWithRetry()) return;
            EmptyClipboard();
            UIntPtr bytes = new UIntPtr((ulong)(text.Length + 1) * 2UL);
            IntPtr hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hMem != IntPtr.Zero) {
                IntPtr pointer = GlobalLock(hMem);
                if (pointer != IntPtr.Zero) {
                    GCHandle pinned = default(GCHandle);
                    try {
                        pinned = GCHandle.Alloc(text, GCHandleType.Pinned);
                        if (text.Length > 0) {
                            CopyMemory(pointer, pinned.AddrOfPinnedObject(), new UIntPtr((ulong)text.Length * 2UL));
                        }
                    } finally {
                        if (pinned.IsAllocated) pinned.Free();
                    }
                    Marshal.WriteInt16(new IntPtr(pointer.ToInt64() + (long)text.Length * 2L), 0);
                    GlobalUnlock(hMem);
                    if (SetClipboardData(CF_UNICODETEXT, hMem) == IntPtr.Zero) {
                        GlobalFree(hMem);
                    }
                } else {
                    GlobalFree(hMem);
                }
            }
            CloseClipboard();
        }

        // 直寫原生剪貼簿記憶體區塊：在轉換執行期間由多執行緒直接從 L2 快取寫入，省去 700MB 中繼陣列與後段拼接複製
        static IntPtr AllocateDirectOutputBlock(int totalLen, out IntPtr lockedPtr) {
            lockedPtr = IntPtr.Zero;
            UIntPtr bytes = new UIntPtr((ulong)(totalLen + 1) * 2UL);
            IntPtr hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hMem == IntPtr.Zero) return IntPtr.Zero;
            lockedPtr = GlobalLock(hMem);
            if (lockedPtr == IntPtr.Zero) {
                GlobalFree(hMem);
                return IntPtr.Zero;
            }
            return hMem;
        }

        static void FinalizeDirectOutputToClipboard(
            IntPtr hMem,
            IntPtr lockedPtr,
            int totalLen,
            List<int> cutsList,
            char[][] overflowChunks,
            bool anyLengthChanged,
            int totalReplaceCount,
            int threadCount) {

            if (hMem == IntPtr.Zero) return;

            if (totalReplaceCount <= 0) {
                GlobalUnlock(hMem);
                GlobalFree(hMem);
                return;
            }

            if (!anyLengthChanged) {
                Marshal.WriteInt16(new IntPtr(lockedPtr.ToInt64() + (long)totalLen * 2L), 0);
                GlobalUnlock(hMem);

                if (!OpenClipboardWithRetry()) {
                    GlobalFree(hMem);
                    return;
                }
                EmptyClipboard();
                if (SetClipboardData(CF_UNICODETEXT, hMem) == IntPtr.Zero) {
                    GlobalFree(hMem);
                }
                CloseClipboard();
                return;
            }

            // 罕見情況：有微區塊發生長度變更，平行組裝最終精確長度區塊並釋放原區塊
            int totalChunks = cutsList.Count - 1;
            long[] chunkDstOffsets = new long[totalChunks];
            long finalTotalLen = 0;
            for (int t = 0; t < totalChunks; t++) {
                chunkDstOffsets[t] = finalTotalLen;
                char[] ov = overflowChunks[t];
                if (ov != null) finalTotalLen += ov.Length;
                else finalTotalLen += (cutsList[t + 1] - cutsList[t]);
            }

            if (finalTotalLen > 2147483646L) {
                GlobalUnlock(hMem);
                GlobalFree(hMem);
                return;
            }

            IntPtr hFinal = GlobalAlloc(GMEM_MOVEABLE, new UIntPtr((ulong)(finalTotalLen + 1) * 2UL));
            if (hFinal == IntPtr.Zero) {
                GlobalUnlock(hMem);
                GlobalFree(hMem);
                return;
            }
            IntPtr finalPtr = GlobalLock(hFinal);
            if (finalPtr == IntPtr.Zero) {
                GlobalFree(hFinal);
                GlobalUnlock(hMem);
                GlobalFree(hMem);
                return;
            }

            long srcBaseAddr = lockedPtr.ToInt64();
            long dstBaseAddr = finalPtr.ToInt64();

            try {
                System.Threading.Tasks.ParallelOptions opts = new System.Threading.Tasks.ParallelOptions {
                    MaxDegreeOfParallelism = Math.Max(1, Math.Min(threadCount, 16))
                };

                System.Threading.Tasks.Parallel.For(0, totalChunks, opts, (int t) => {
                    long dstOffset = chunkDstOffsets[t];
                    char[] ov = overflowChunks[t];
                    if (ov != null) {
                        if (ov.Length == 0) return;
                        GCHandle pinnedOv = default(GCHandle);
                        try {
                            pinnedOv = GCHandle.Alloc(ov, GCHandleType.Pinned);
                            CopyMemory(
                                new IntPtr(dstBaseAddr + dstOffset * 2L),
                                pinnedOv.AddrOfPinnedObject(),
                                new UIntPtr((ulong)ov.Length * 2UL));
                        } finally {
                            if (pinnedOv.IsAllocated) pinnedOv.Free();
                        }
                    } else {
                        int srcStart = cutsList[t];
                        int srcLen = cutsList[t + 1] - srcStart;
                        if (srcLen <= 0) return;
                        CopyMemory(
                            new IntPtr(dstBaseAddr + dstOffset * 2L),
                            new IntPtr(srcBaseAddr + (long)srcStart * 2L),
                            new UIntPtr((ulong)srcLen * 2UL));
                    }
                });

                Marshal.WriteInt16(new IntPtr(dstBaseAddr + finalTotalLen * 2L), 0);
            } finally {
                GlobalUnlock(hMem);
                GlobalFree(hMem);
                GlobalUnlock(hFinal);
            }

            if (!OpenClipboardWithRetry()) {
                GlobalFree(hFinal);
                return;
            }
            EmptyClipboard();
            if (SetClipboardData(CF_UNICODETEXT, hFinal) == IntPtr.Zero) {
                GlobalFree(hFinal);
            }
            CloseClipboard();
        }

        class TrieNode {
            struct ChildEntry {
                public char Key;
                public TrieNode Node;
            }

            char SingleChildKey;
            TrieNode SingleChildNode;
            ChildEntry[] Children; // SmallChildCount 2..4: 線性陣列; TableMask != 0: 2次冪開放定址雜湊表
            int SmallChildCount;   // 0=無子節點, 1=單子內聯, 2..4=線性小陣列, >4 時為已插入子節點數 (TableMask != 0)
            int TableMask;

            public string Value;
            public ulong FastMask;
            public ulong FastMask2; // 第二指紋：字元第 6~11 位，降低第一層低 6 位碰撞
            public double LogFreq = -18.0; // Jieba 分詞對數頻率
            public double JiebaBaseScore; // DAG 候選詞固定加扣分預先計算結果 (根節點已預合併一對多懲罰)

            public bool IsValidWord; // 預先計算 (LogFreq != -18.0 || Value != null)
            public bool IsVisionAnchor;
            public bool IsVisionVocab;
            public bool IsContextAnchor;

            public bool HasChildren {
                get { return FastMask != 0; }
            }

            public bool TryGetChild(char key, out TrieNode node) {
                int mask = TableMask;
                if (mask != 0) {
                    ChildEntry[] tbl = Children;
                    int slot = (key ^ (key >> 7)) & mask;
                    while (true) {
                        TrieNode n = tbl[slot].Node;
                        if (n == null) {
                            node = null;
                            return false;
                        }
                        if (tbl[slot].Key == key) {
                            node = n;
                            return true;
                        }
                        slot = (slot + 1) & mask;
                    }
                }

                int cnt = SmallChildCount;
                if (cnt == 1) {
                    if (SingleChildKey == key) {
                        node = SingleChildNode;
                        return true;
                    }
                    node = null;
                    return false;
                }

                if (cnt > 0) {
                    ChildEntry[] tbl = Children;
                    if (tbl[0].Key == key) { node = tbl[0].Node; return true; }
                    if (cnt > 1 && tbl[1].Key == key) { node = tbl[1].Node; return true; }
                    if (cnt > 2 && tbl[2].Key == key) { node = tbl[2].Node; return true; }
                    if (cnt > 3 && tbl[3].Key == key) { node = tbl[3].Node; return true; }
                }

                node = null;
                return false;
            }

            public void PrepareJiebaBaseScore(
                int wordLen,
                double rootOneToManyPenalty,
                double dictBonus2,
                double dictBonus3,
                double dictBonus4,
                double freqBonusGodly,
                double freqBonusLegendary,
                double freqBonusEpic,
                double freqBonusElite,
                double freqBonusHigh,
                double freqBonusMid,
                double freqBonusLow,
                double freqBonusFew,
                double penaltyVision2,
                double penaltyVision3,
                double penaltyCtx,
                double bonusVisionVocab) {

                double wordFreq = LogFreq;
                IsValidWord = (wordFreq != -18.0 || Value != null);

                // A：詞典加分機制預先計算
                double dictBonus = 0;
                if (wordLen > 1 && Value != null) {
                    if (wordLen >= 4) dictBonus = dictBonus4;
                    else if (wordLen == 3) dictBonus = dictBonus3;
                    else dictBonus = dictBonus2;
                }

                // A-2：結巴詞頻分層加分 (8階梯) + 長度給分預先計算
                double freqBonus = 0;
                if (wordLen > 1 && wordFreq != -18.0) {
                    if (wordFreq > -9.2) freqBonus = freqBonusGodly;
                    else if (wordFreq > -9.9) freqBonus = freqBonusLegendary;
                    else if (wordFreq > -10.3) freqBonus = freqBonusEpic;
                    else if (wordFreq > -11.0) freqBonus = freqBonusElite;
                    else if (wordFreq > -13.3) freqBonus = freqBonusHigh;
                    else if (wordFreq > -15.5) freqBonus = freqBonusMid;
                    else if (wordFreq > -16.5) freqBonus = freqBonusLow;
                    else freqBonus = freqBonusFew;

                    if (wordLen >= 4) freqBonus += 9.0;
                    else if (wordLen == 3) freqBonus += 3.0;
                }

                // C：Set 精確加扣分預先計算
                double extraWeight = 0;
                if (wordLen > 1) {
                    if (IsVisionAnchor) {
                        extraWeight += (wordLen == 2) ? penaltyVision2 : penaltyVision3;
                    }
                    if (IsContextAnchor) {
                        extraWeight += penaltyCtx;
                    }
                    if (IsVisionVocab) {
                        extraWeight += bonusVisionVocab;
                    }
                } else {
                    extraWeight = rootOneToManyPenalty;
                }

                JiebaBaseScore = wordFreq + dictBonus + freqBonus + extraWeight;

                if (TableMask != 0) {
                    ChildEntry[] tbl = Children;
                    for (int i = 0; i < tbl.Length; i++) {
                        TrieNode childNode = tbl[i].Node;
                        if (childNode != null) {
                            childNode.PrepareJiebaBaseScore(
                                wordLen + 1, 0.0,
                                dictBonus2, dictBonus3, dictBonus4,
                                freqBonusGodly, freqBonusLegendary, freqBonusEpic, freqBonusElite,
                                freqBonusHigh, freqBonusMid, freqBonusLow, freqBonusFew,
                                penaltyVision2, penaltyVision3, penaltyCtx, bonusVisionVocab);
                        }
                    }
                } else if (SmallChildCount == 1) {
                    SingleChildNode.PrepareJiebaBaseScore(
                        wordLen + 1, 0.0,
                        dictBonus2, dictBonus3, dictBonus4,
                        freqBonusGodly, freqBonusLegendary, freqBonusEpic, freqBonusElite,
                        freqBonusHigh, freqBonusMid, freqBonusLow, freqBonusFew,
                        penaltyVision2, penaltyVision3, penaltyCtx, bonusVisionVocab);
                } else if (SmallChildCount > 1) {
                    for (int i = 0; i < SmallChildCount; i++) {
                        Children[i].Node.PrepareJiebaBaseScore(
                            wordLen + 1, 0.0,
                            dictBonus2, dictBonus3, dictBonus4,
                            freqBonusGodly, freqBonusLegendary, freqBonusEpic, freqBonusElite,
                            freqBonusHigh, freqBonusMid, freqBonusLow, freqBonusFew,
                            penaltyVision2, penaltyVision3, penaltyCtx, bonusVisionVocab);
                    }
                }
            }

            void InsertIntoHashTable(ChildEntry[] tbl, int mask, char key, TrieNode node) {
                int slot = (key ^ (key >> 7)) & mask;
                while (tbl[slot].Node != null) {
                    slot = (slot + 1) & mask;
                }
                tbl[slot].Key = key;
                tbl[slot].Node = node;
            }

            public TrieNode GetOrAddChild(char key) {
                int mask = TableMask;
                if (mask != 0) {
                    ChildEntry[] tbl = Children;
                    int slot = (key ^ (key >> 7)) & mask;
                    while (true) {
                        TrieNode existing = tbl[slot].Node;
                        if (existing == null) break;
                        if (tbl[slot].Key == key) return existing;
                        slot = (slot + 1) & mask;
                    }

                    // 負載因子門檻 ~0.625 時擴容 2 倍，維持 O(1) 探測長度
                    if ((SmallChildCount + 1) * 8 > tbl.Length * 5) {
                        int newCap = tbl.Length << 1;
                        int newMask = newCap - 1;
                        ChildEntry[] nextTbl = new ChildEntry[newCap];
                        for (int i = 0; i < tbl.Length; i++) {
                            if (tbl[i].Node != null) {
                                InsertIntoHashTable(nextTbl, newMask, tbl[i].Key, tbl[i].Node);
                            }
                        }
                        TrieNode added = new TrieNode();
                        InsertIntoHashTable(nextTbl, newMask, key, added);
                        Children = nextTbl;
                        TableMask = newMask;
                        SmallChildCount++;
                        return added;
                    }

                    TrieNode created = new TrieNode();
                    tbl[slot].Key = key;
                    tbl[slot].Node = created;
                    SmallChildCount++;
                    return created;
                }

                if (SmallChildCount == 0) {
                    TrieNode node = new TrieNode();
                    SingleChildKey = key;
                    SingleChildNode = node;
                    SmallChildCount = 1;
                    return node;
                }

                if (SmallChildCount == 1) {
                    if (SingleChildKey == key) return SingleChildNode;
                    TrieNode node = new TrieNode();
                    Children = new ChildEntry[4];
                    Children[0].Key = SingleChildKey;
                    Children[0].Node = SingleChildNode;
                    Children[1].Key = key;
                    Children[1].Node = node;
                    SingleChildNode = null;
                    SingleChildKey = '\0';
                    SmallChildCount = 2;
                    return node;
                }

                for (int i = 0; i < SmallChildCount; i++) {
                    if (Children[i].Key == key) return Children[i].Node;
                }

                TrieNode newNode = new TrieNode();
                if (SmallChildCount < 4) {
                    Children[SmallChildCount].Key = key;
                    Children[SmallChildCount].Node = newNode;
                    SmallChildCount++;
                    return newNode;
                }

                // 升級為 16 格 2 次冪開放定址雜湊表 (無 Dictionary 物件與 % 除法開銷)
                ChildEntry[] old = Children;
                ChildEntry[] hashTbl = new ChildEntry[16];
                const int initMask = 15;
                for (int i = 0; i < SmallChildCount; i++) {
                    InsertIntoHashTable(hashTbl, initMask, old[i].Key, old[i].Node);
                }
                InsertIntoHashTable(hashTbl, initMask, key, newNode);
                Children = hashTbl;
                TableMask = initMask;
                SmallChildCount++;
                return newNode;
            }
        }

        // HMM 模型結構定義 (扁平分離陣列 + 展開轉移矩陣，避免二維陣列與乘法索引開銷)
        class HmmModel {
            public double start0 = -3.14e100, start1 = -3.14e100, start2 = -3.14e100, start3 = -3.14e100;
            public double t00 = -3.14e100, t01 = -3.14e100, t02 = -3.14e100, t03 = -3.14e100;
            public double t10 = -3.14e100, t11 = -3.14e100, t12 = -3.14e100, t13 = -3.14e100;
            public double t20 = -3.14e100, t21 = -3.14e100, t22 = -3.14e100, t23 = -3.14e100;
            public double t30 = -3.14e100, t31 = -3.14e100, t32 = -3.14e100, t33 = -3.14e100;
            public double[] emitB = new double[65536];
            public double[] emitM = new double[65536];
            public double[] emitE = new double[65536];
            public double[] emitS = new double[65536];

            public HmmModel() {
                for (int k = 0; k < 65536; k++) {
                    emitB[k] = -3.14e100;
                    emitM[k] = -3.14e100;
                    emitE[k] = -3.14e100;
                    emitS[k] = -3.14e100;
                }
            }

            public double[] GetEmitArray(int state) {
                if (state == 0) return emitB;
                if (state == 1) return emitM;
                if (state == 2) return emitE;
                return emitS;
            }

            public void SetStart(int state, double val) {
                if (state == 0) start0 = val;
                else if (state == 1) start1 = val;
                else if (state == 2) start2 = val;
                else start3 = val;
            }

            public void SetTrans(int fromState, int toState, double val) {
                if (fromState == 0) {
                    if (toState == 0) t00 = val; else if (toState == 1) t01 = val; else if (toState == 2) t02 = val; else t03 = val;
                } else if (fromState == 1) {
                    if (toState == 0) t10 = val; else if (toState == 1) t11 = val; else if (toState == 2) t12 = val; else t13 = val;
                } else if (fromState == 2) {
                    if (toState == 0) t20 = val; else if (toState == 1) t21 = val; else if (toState == 2) t22 = val; else t23 = val;
                } else {
                    if (toState == 0) t30 = val; else if (toState == 1) t31 = val; else if (toState == 2) t32 = val; else t33 = val;
                }
            }
        }

        static HashSet<string> VisionAnchors = new HashSet<string>(StringComparer.Ordinal);
        static HashSet<string> VisionVocabs = new HashSet<string>(StringComparer.Ordinal);
        static HashSet<string> ContextLogicAnchors = new HashSet<string>(StringComparer.Ordinal);

        // ContextLogic 微型規則結構
        class ContextRule {
            public List<ContextCondition> Conditions = new List<ContextCondition>();
            public ContextCondition[] ConditionArray;
            public string Target;
        }

        class ContextCondition {
            public int Offset;
            public bool IsExclude;
            public string CharSet;
            public bool IsSn2;
            public bool IsSingleChar;
            public char SingleChar;
            public ulong Mask1;
            public ulong Mask2;
            public int[] CharHashTable;
            public int HashMask;

            public void CompileMatcher() {
                if (IsSn2 || string.IsNullOrEmpty(CharSet)) return;
                if (CharSet.Length == 1) {
                    IsSingleChar = true;
                    SingleChar = CharSet[0];
                    Mask1 = 1UL << (SingleChar & 63);
                    Mask2 = 1UL << ((SingleChar >> 6) & 63);
                    return;
                }
                ulong m1 = 0;
                ulong m2 = 0;
                for (int i = 0; i < CharSet.Length; i++) {
                    char ch = CharSet[i];
                    m1 |= 1UL << (ch & 63);
                    m2 |= 1UL << ((ch >> 6) & 63);
                }
                Mask1 = m1;
                Mask2 = m2;

                if (CharSet.Length > 8) {
                    int size = 16;
                    int minSize = CharSet.Length * 2;
                    while (size < minSize) size <<= 1;
                    int[] table = new int[size];
                    int mask = size - 1;
                    for (int i = 0; i < CharSet.Length; i++) {
                        char ch = CharSet[i];
                        int val = ch + 1;
                        int slot = (ch ^ (ch >> 6)) & mask;
                        while (table[slot] != 0 && table[slot] != val) {
                            slot = (slot + 1) & mask;
                        }
                        table[slot] = val;
                    }
                    CharHashTable = table;
                    HashMask = mask;
                }
            }
        }

        static Dictionary<char, List<ContextRule>> FastContextRules = new Dictionary<char, List<ContextRule>>();
        static ContextRule[][] FastContextRuleArray = new ContextRule[65536][];
        static bool[] HasContextLogic = new bool[65536];
        static HashSet<uint> Sn2Set = new HashSet<uint>();
        static ulong Sn2FirstMask1 = 0;
        static ulong Sn2FirstMask2 = 0;
        static bool HasCompiledContextLogic = false;

        // PhraseLogic 邏輯
        class PhraseRule {
            public string Key;
            public string Target;

            public List<string> LeftIncludes = new List<string>();
            public List<string> LeftExcludes = new List<string>();
            public List<string> RightIncludes = new List<string>();
            public List<string> RightExcludes = new List<string>();

            public string[] LeftAtIncludes;
            public string[] LeftContainsIncludes;
            public string[] LeftAtExcludes;
            public string[] LeftContainsExcludes;
            public string[] RightAtIncludes;
            public string[] RightContainsIncludes;
            public string[] RightAtExcludes;
            public string[] RightContainsExcludes;
            public int IncludeRuleCount;

            public int WindowSize = 6;
            public int PunctuationMode = 1; // 預設 1 為穿越，0 為不穿越防火牆
            public int LengthThreshold = 4; // 門檻參數
        }

        // BoostCVT 專用的精簡 JSEE 結構擷取器。
        sealed class JseeStructureExtractor {
            readonly string source;
            readonly Dictionary<string, int> values = new Dictionary<string, int>(StringComparer.Ordinal);

            public JseeStructureExtractor(string text) {
                source = text ?? "";
                IndexConstants();
            }

            static bool IsIdStart(char c) {
                return char.IsLetter(c) || c == '_' || c == '$';
            }

            static bool IsIdChar(char c) {
                return char.IsLetterOrDigit(c) || c == '_' || c == '$';
            }

            int SkipQuoted(int p) {
                char quote = source[p++];
                int len = source.Length;
                bool escaped = false;
                while (p < len) {
                    char c = source[p++];
                    if (escaped) escaped = false;
                    else if (c == '\\') escaped = true;
                    else if (c == quote) return p;
                }
                return len;
            }

            int SkipTrivia(int p) {
                int len = source.Length;
                while (p < len) {
                    if (char.IsWhiteSpace(source[p])) { p++; continue; }
                    if (p + 1 < len && source[p] == '/') {
                        if (source[p + 1] == '/') {
                            p += 2;
                            while (p < len && source[p] != '\r' && source[p] != '\n') p++;
                            continue;
                        }
                        if (source[p + 1] == '*') {
                            p += 2;
                            while (p + 1 < len && !(source[p] == '*' && source[p + 1] == '/')) p++;
                            if (p + 1 < len) p += 2;
                            continue;
                        }
                    }
                    break;
                }
                return p;
            }

            void IndexConstants() {
                int p = 0;
                int len = source.Length;
                while (p < len) {
                    char c = source[p];
                    if (c == '"' || c == '\'' || c == '`') { p = SkipQuoted(p); continue; }
                    if (p + 1 < len && c == '/' && source[p + 1] == '/') {
                        p += 2;
                        while (p < len && source[p] != '\r' && source[p] != '\n') p++;
                        continue;
                    }
                    if (p + 1 < len && c == '/' && source[p + 1] == '*') {
                        p += 2;
                        while (p + 1 < len && !(source[p] == '*' && source[p + 1] == '/')) p++;
                        if (p + 1 < len) p += 2;
                        continue;
                    }
                    if (!IsIdStart(c)) { p++; continue; }

                    int token = p++;
                    while (p < len && IsIdChar(source[p])) p++;
                    if (p - token != 5 || string.CompareOrdinal(source, token, "const", 0, 5) != 0) continue;

                    p = SkipTrivia(p);
                    if (p >= len || !IsIdStart(source[p])) continue;
                    int nameStart = p++;
                    while (p < len && IsIdChar(source[p])) p++;
                    string name = source.Substring(nameStart, p - nameStart);
                    p = SkipTrivia(p);
                    if (p >= len || source[p] != '=') continue;
                    p = SkipTrivia(p + 1);
                    if (p < len && !values.ContainsKey(name)) values.Add(name, p);
                }
            }

            int Match(int open, char left, char right) {
                int len = source.Length;
                if (open < 0 || open >= len || source[open] != left) return -1;
                int depth = 0;
                for (int p = open; p < len; p++) {
                    char c = source[p];
                    if (c == '"' || c == '\'' || c == '`') { p = SkipQuoted(p) - 1; continue; }
                    if (p + 1 < len && c == '/' && source[p + 1] == '/') {
                        p += 2;
                        while (p < len && source[p] != '\r' && source[p] != '\n') p++;
                        continue;
                    }
                    if (p + 1 < len && c == '/' && source[p + 1] == '*') {
                        p += 2;
                        while (p + 1 < len && !(source[p] == '*' && source[p + 1] == '/')) p++;
                        if (p + 1 < len) p++;
                        continue;
                    }
                    if (c == left) depth++;
                    else if (c == right && --depth == 0) return p;
                }
                return -1;
            }

            bool TryBody(string name, char left, char right, out string body) {
                body = null;
                int p, end;
                if (!values.TryGetValue(name, out p) || p >= source.Length || source[p] != left) return false;
                end = Match(p, left, right);
                if (end < 0) return false;
                body = source.Substring(p + 1, end - p - 1);
                return true;
            }

            public bool TryGetConstString(string name, out string value) {
                value = null;
                int p;
                if (!values.TryGetValue(name, out p) || p >= source.Length || (source[p] != '"' && source[p] != '\'')) return false;
                int end = SkipQuoted(p);
                if (end <= p + 1 || source[end - 1] != source[p]) return false;
                value = source.Substring(p + 1, end - p - 2);
                return true;
            }

            public bool TryGetConstTemplate(string name, out string value) {
                value = null;
                int p;
                if (!values.TryGetValue(name, out p) || p >= source.Length || source[p] != '`') return false;
                int end = SkipQuoted(p);
                if (end <= p + 1 || source[end - 1] != '`') return false;
                value = source.Substring(p + 1, end - p - 2);
                return true;
            }

            public bool TryGetConstObjectBody(string name, out string body) {
                return TryBody(name, '{', '}', out body);
            }

            public bool TryGetConstSetBody(string name, out string body) {
                body = null;
                int p;
                if (!values.TryGetValue(name, out p) || p + 3 > source.Length ||
                    string.CompareOrdinal(source, p, "new", 0, 3) != 0) return false;
                p = SkipTrivia(p + 3);
                if (p + 3 > source.Length || string.CompareOrdinal(source, p, "Set", 0, 3) != 0) return false;
                p = SkipTrivia(p + 3);
                if (p >= source.Length || source[p] != '(') return false;
                p = SkipTrivia(p + 1);
                if (p >= source.Length || source[p] != '[') return false;
                int end = Match(p, '[', ']');
                if (end < 0) return false;
                body = source.Substring(p + 1, end - p - 1);
                return true;
            }
        }

        static Dictionary<char, List<PhraseRule>> FastPhraseRules = new Dictionary<char, List<PhraseRule>>();
        static PhraseRule[][] FastPhraseRuleArray = new PhraseRule[65536][];
        static bool[] HasPhraseLogicStart = new bool[65536];
        static int[] MaxPhraseThreshold = new int[65536];

        static bool[] IsBarrierSymbol = new bool[65536];

        static readonly string[] EmptyStringArray = new string[0];
        static readonly char[] EmptyCharArray = new char[0];

        static void SplitPhraseTags(List<string> rawTags, out string[] atTags, out string[] containsTags) {
            if (rawTags == null || rawTags.Count == 0) {
                atTags = EmptyStringArray;
                containsTags = EmptyStringArray;
                return;
            }
            List<string> atList = null;
            List<string> containsList = null;
            for (int i = 0; i < rawTags.Count; i++) {
                string tag = rawTags[i];
                if (string.IsNullOrEmpty(tag)) continue;
                if (tag[0] == '@') {
                    if (atList == null) atList = new List<string>();
                    atList.Add(tag.Substring(1));
                } else {
                    if (containsList == null) containsList = new List<string>();
                    containsList.Add(tag);
                }
            }
            atTags = atList != null ? atList.ToArray() : EmptyStringArray;
            containsTags = containsList != null ? containsList.ToArray() : EmptyStringArray;
        }

        static void PreparePhraseRule(PhraseRule rule) {
            SplitPhraseTags(rule.LeftIncludes, out rule.LeftAtIncludes, out rule.LeftContainsIncludes);
            SplitPhraseTags(rule.LeftExcludes, out rule.LeftAtExcludes, out rule.LeftContainsExcludes);
            SplitPhraseTags(rule.RightIncludes, out rule.RightAtIncludes, out rule.RightContainsIncludes);
            SplitPhraseTags(rule.RightExcludes, out rule.RightAtExcludes, out rule.RightContainsExcludes);
            rule.IncludeRuleCount = rule.LeftAtIncludes.Length + rule.LeftContainsIncludes.Length + rule.RightAtIncludes.Length + rule.RightContainsIncludes.Length;
        }

        static bool IsExactMatchAt(char[] input, int inputLen, int start, string target) {
            if (target == null) return false;
            int tLen = target.Length;
            if (start < 0 || start + tLen > inputLen) return false;
            for (int i = 0; i < tLen; i++) {
                if (input[start + i] != target[i]) return false;
            }
            return true;
        }

        static bool HasLeftAtMatch(char[] input, int inputLen, int absoluteIdx, string[] tags) {
            if (tags == null || tags.Length == 0) return false;
            for (int i = 0; i < tags.Length; i++) {
                string tag = tags[i];
                if (IsExactMatchAt(input, inputLen, absoluteIdx - tag.Length, tag)) return true;
            }
            return false;
        }

        static bool HasRightAtMatch(char[] input, int inputLen, int rightStart, string[] tags) {
            if (tags == null || tags.Length == 0) return false;
            for (int i = 0; i < tags.Length; i++) {
                if (IsExactMatchAt(input, inputLen, rightStart, tags[i])) return true;
            }
            return false;
        }

        static bool IntrospectiveContains(char[] src, int viewStart, int viewLen, string target) {
            int tLen = target.Length;
            if (tLen == 0) return true;
            if (tLen > viewLen) return false;
            char first = target[0];
            int limit = viewStart + viewLen - tLen;
            if (tLen == 1) {
                for (int p = viewStart; p <= limit; p++) {
                    if (src[p] == first) return true;
                }
                return false;
            }
            for (int p = viewStart; p <= limit; p++) {
                if (src[p] == first) {
                    int k = 1;
                    while (k < tLen && src[p + k] == target[k]) k++;
                    if (k == tLen) return true;
                }
            }
            return false;
        }

        static bool HasContainsMatch(char[] input, int viewStart, int viewLen, string[] tags) {
            if (tags == null || tags.Length == 0 || viewLen <= 0) return false;
            for (int i = 0; i < tags.Length; i++) {
                if (IntrospectiveContains(input, viewStart, viewLen, tags[i])) return true;
            }
            return false;
        }

        static void LoadPhraseLogic(string source, JseeStructureExtractor extractor, Func<string, string> applyTWVariants) {
            FastPhraseRules.Clear();
            Array.Clear(FastPhraseRuleArray, 0, FastPhraseRuleArray.Length);
            Array.Clear(HasPhraseLogicStart, 0, HasPhraseLogicStart.Length);
            Array.Clear(MaxPhraseThreshold, 0, MaxPhraseThreshold.Length);
            Array.Clear(IsBarrierSymbol, 0, IsBarrierSymbol.Length);

            // 標點符號防火牆
            string barriers = "。.，,！!？?；;…\n\r";
            foreach (char c in barriers) IsBarrierSymbol[c] = true;

            string phraseLogicBody;
            if (!extractor.TryGetConstObjectBody("PhraseLogic", out phraseLogicBody)) {
                Match legacyMatch = Regex.Match(source, @"const\s+PhraseLogic\s*=\s*\{(.*?)\};", RegexOptions.Singleline);
                if (!legacyMatch.Success) return;
                phraseLogicBody = legacyMatch.Groups[1].Value;
            }
            var matches = Regex.Matches(phraseLogicBody, @"""(?<k>[^""]+)"":\s*""(?<v>[^""]+)""");

            foreach (Match entry in matches) {
                string k = entry.Groups["k"].Value;
                string v = entry.Groups["v"].Value;
                v = v.Replace('\t', ' ');

                PhraseRule rule = new PhraseRule();
                rule.Key = k;

                int wSize = 6;
                int pMode = 1;
                int lThres = 4;

                Match paramMatch = Regex.Match(v, @"\{(?<w>[1-9])\s*,\s*(?<p>[01])(?:\s*,\s*(?<t>[4-9]))?\}");
                if (paramMatch.Success) {
                    int.TryParse(paramMatch.Groups["w"].Value, out wSize);
                    int.TryParse(paramMatch.Groups["p"].Value, out pMode);
                    if (paramMatch.Groups["t"].Success) {
                        int.TryParse(paramMatch.Groups["t"].Value, out lThres);
                    }
                    v = v.Substring(0, paramMatch.Index).Trim();
                }
                rule.WindowSize = wSize;
                rule.PunctuationMode = pMode;
                rule.LengthThreshold = lThres;

                var parts = v.Split(new char[] { '[', ']' }, StringSplitOptions.RemoveEmptyEntries);
                var targets = parts[0].Split(' ');

                string rawTarget = targets.Length > 1 ? targets[1] : targets[0];
                rule.Target = !string.IsNullOrEmpty(rawTarget) ? applyTWVariants(rawTarget) : rawTarget;

                if (parts.Length > 1) {
                    foreach (var tag in parts[1].Split('|')) {
                        if (string.IsNullOrEmpty(tag)) continue;
                        if (tag[0] == '!') {
                            rule.LeftExcludes.Add(tag.Substring(1));
                        } else {
                            rule.LeftIncludes.Add(tag);
                        }
                    }
                }

                if (parts.Length > 2) {
                    foreach (var tag in parts[2].Split('|')) {
                        if (string.IsNullOrEmpty(tag)) continue;
                        if (tag[0] == '!') {
                            rule.RightExcludes.Add(tag.Substring(1));
                        } else {
                            rule.RightIncludes.Add(tag);
                        }
                    }
                }

                if (k.Length > 0) {
                    char firstChar = k[0];
                    if (!HasPhraseLogicStart[firstChar]) {
                        HasPhraseLogicStart[firstChar] = true;
                        FastPhraseRules[firstChar] = new List<PhraseRule>();
                        MaxPhraseThreshold[firstChar] = 4;
                    }

                    if (rule.LengthThreshold > MaxPhraseThreshold[firstChar]) {
                        MaxPhraseThreshold[firstChar] = rule.LengthThreshold;
                    }
                    PreparePhraseRule(rule);
                    FastPhraseRules[firstChar].Add(rule);
                }
            }

            foreach (KeyValuePair<char, List<PhraseRule>> kvp in FastPhraseRules) {
                FastPhraseRuleArray[kvp.Key] = kvp.Value.ToArray();
            }
        }

        static bool TryApplyPhraseLogic(int i, int start, int len, char[] input, int inputLen, ref int localReplaceCount, out string matchedTarget, out int matchLen) {
            matchedTarget = null;
            matchLen = 0;

            char firstChar = input[start + i];
            if (!HasPhraseLogicStart[firstChar]) return false;

            PhraseRule[] rules = FastPhraseRuleArray[firstChar];
            if (rules == null || rules.Length == 0) return false;

            int absoluteIdx = start + i;
            PhraseRule targetRule = null;
            int maxKeyLen = 0;

            for (int rIdx = 0; rIdx < rules.Length; rIdx++) {
                PhraseRule rule = rules[rIdx];
                string pKey = rule.Key;
                int pKeyLen = pKey.Length;

                if (pKeyLen > maxKeyLen && i + pKeyLen <= len) {
                    bool keyMatch = true;
                    for (int k = 0; k < pKeyLen; k++) {
                        if (input[absoluteIdx + k] != pKey[k]) { keyMatch = false; break; }
                    }

                    if (keyMatch) {
                        maxKeyLen = pKeyLen;
                        targetRule = rule;
                    }
                }
            }

            if (targetRule == null) return false;

            PhraseRule finalRule = targetRule;
            int finalKeyLen = finalRule.Key.Length;

            int currentWinSize = finalRule.WindowSize;
            bool pBarrierActive = finalRule.PunctuationMode == 0;

            // 向左計算視窗
            int leftStart = absoluteIdx;
            int scanLeftCount = 0;
            while (leftStart > 0 && scanLeftCount < currentWinSize) {
                char leftChar = input[leftStart - 1];
                if (pBarrierActive && IsBarrierSymbol[leftChar]) break;
                leftStart--;
                scanLeftCount++;
            }
            int leftLen = absoluteIdx - leftStart;

            // 向右計算視窗
            int rightStart = absoluteIdx + finalKeyLen;
            int rightEndLimit = Math.Min(start + len, rightStart + currentWinSize);
            int rightScanEnd = rightStart;
            while (rightScanEnd < rightEndLimit) {
                char rightChar = input[rightScanEnd];
                if (pBarrierActive && IsBarrierSymbol[rightChar]) break;
                rightScanEnd++;
            }
            int rightLen = rightScanEnd - rightStart;

            if (HasLeftAtMatch(input, inputLen, absoluteIdx, finalRule.LeftAtExcludes) ||
                HasContainsMatch(input, leftStart, leftLen, finalRule.LeftContainsExcludes) ||
                HasRightAtMatch(input, inputLen, rightStart, finalRule.RightAtExcludes) ||
                HasContainsMatch(input, rightStart, rightLen, finalRule.RightContainsExcludes)) {
                return false;
            }

            bool isTriggered =
                HasLeftAtMatch(input, inputLen, absoluteIdx, finalRule.LeftAtIncludes) ||
                HasContainsMatch(input, leftStart, leftLen, finalRule.LeftContainsIncludes) ||
                HasRightAtMatch(input, inputLen, rightStart, finalRule.RightAtIncludes) ||
                HasContainsMatch(input, rightStart, rightLen, finalRule.RightContainsIncludes);

            if (finalRule.IncludeRuleCount == 0 || isTriggered) {
                localReplaceCount++;
                matchedTarget = finalRule.Target;
                matchLen = finalKeyLen;
                return true;
            }

            return false;
        }

        static string EvaluateContextLogic(char anchorChar, int idx, char[] text, int textLen) {
            ContextRule[] rules = FastContextRuleArray[anchorChar];
            if (rules == null) return null;

            for (int r = 0; r < rules.Length; r++) {
                ContextRule rule = rules[r];
                ContextCondition[] conds = rule.ConditionArray;
                bool isMatch = true;

                for (int i = 0; i < conds.Length; i++) {
                    ContextCondition cond = conds[i];
                    int targetIdx = idx + cond.Offset;

                    if (cond.IsSn2) {
                        bool exists = false;
                        if (targetIdx >= 0 && targetIdx + 1 < textLen) {
                            char c0 = text[targetIdx];
                            if ((Sn2FirstMask1 & (1UL << (c0 & 63))) != 0 &&
                                (Sn2FirstMask2 & (1UL << ((c0 >> 6) & 63))) != 0) {
                                uint key = ((uint)c0 << 16) | text[targetIdx + 1];
                                if (Sn2Set.Contains(key)) exists = true;
                            }
                        }
                        if (cond.IsExclude) { if (exists) { isMatch = false; break; } }
                        else { if (!exists) { isMatch = false; break; } }
                    } else {
                        char testChar = (targetIdx >= 0 && targetIdx < textLen) ? text[targetIdx] : ' ';
                        bool charExists = false;

                        if (cond.IsSingleChar) {
                            charExists = (testChar == cond.SingleChar);
                        } else if ((cond.Mask1 & (1UL << (testChar & 63))) != 0 &&
                                   (cond.Mask2 & (1UL << ((testChar >> 6) & 63))) != 0) {
                            int[] table = cond.CharHashTable;
                            if (table != null) {
                                int needle = testChar + 1;
                                int mask = cond.HashMask;
                                int slot = (testChar ^ (testChar >> 6)) & mask;
                                while (true) {
                                    int entry = table[slot];
                                    if (entry == 0) break;
                                    if (entry == needle) { charExists = true; break; }
                                    slot = (slot + 1) & mask;
                                }
                            } else {
                                string charSet = cond.CharSet;
                                for (int k = 0; k < charSet.Length; k++) {
                                    if (charSet[k] == testChar) { charExists = true; break; }
                                }
                            }
                        }

                        if (cond.IsExclude) { if (charExists) { isMatch = false; break; } }
                        else { if (!charExists) { isMatch = false; break; } }
                    }
                }
                if (isMatch) return rule.Target;
            }
            return null;
        }

        sealed class CharWriter {
            char[] buffer;
            int length;

            public CharWriter(int capacity) {
                buffer = new char[capacity > 0 ? capacity : 16];
                length = 0;
            }

            public int Length {
                get { return length; }
                set {
                    if (value < 0) value = 0;
                    EnsureCapacity(value);
                    length = value;
                }
            }

            public int Capacity {
                get { return buffer.Length; }
                set { EnsureCapacity(value); }
            }

            void EnsureCapacity(int needed) {
                if (needed <= buffer.Length) return;
                int newSize = buffer.Length;
                if (newSize < 16) newSize = 16;
                while (newSize < needed) {
                    int grown = newSize * 2;
                    if (grown <= newSize) { newSize = needed; break; }
                    newSize = grown;
                }
                char[] next = new char[newSize];
                if (length > 0) Array.Copy(buffer, 0, next, 0, length);
                buffer = next;
            }

            public void Append(char c) {
                EnsureCapacity(length + 1);
                buffer[length++] = c;
            }

            public void Append(string value) {
                if (string.IsNullOrEmpty(value)) return;
                int valueLen = value.Length;
                EnsureCapacity(length + valueLen);
                value.CopyTo(0, buffer, length, valueLen);
                length += valueLen;
            }

            public void Append(char[] source, int startIndex, int count) {
                if (source == null || count <= 0) return;
                EnsureCapacity(length + count);
                Array.Copy(source, startIndex, buffer, length, count);
                length += count;
            }

            public void Append(CharWriter other) {
                if (other == null || other.length <= 0) return;
                EnsureCapacity(length + other.length);
                Array.Copy(other.buffer, 0, buffer, length, other.length);
                length += other.length;
            }

            public char[] ToCharArray() {
                if (length == 0) return EmptyCharArray;
                char[] res = new char[length];
                Array.Copy(buffer, 0, res, 0, length);
                return res;
            }

            public override string ToString() {
                return length == 0 ? string.Empty : new string(buffer, 0, length);
            }
        }

        // 執行緒專屬記憶體池 (L2 快取駐留型微區塊工作緩衝區 + 釘選指標)
        class ThreadState {
            public double[] routeScore;
            public int[] routeNext;
            public TrieNode[] routeNode;
            public int[] bpBuf;
            public int[] spBuf;
            public CharWriter sb = new CharWriter(1024);
            public CharWriter fbSb = new CharWriter(128);

            public char[] chunkOut;
            public GCHandle pinnedChunkOut;
            public IntPtr chunkOutPtr;

            public void EnsureChunkOut(int needed) {
                if (chunkOut != null && chunkOut.Length >= needed) return;
                ReleaseChunkOut();
                int newSize = needed < 262144 ? 262144 : (needed + 4096);
                chunkOut = new char[newSize];
                pinnedChunkOut = GCHandle.Alloc(chunkOut, GCHandleType.Pinned);
                chunkOutPtr = pinnedChunkOut.AddrOfPinnedObject();
            }

            public void ReleaseChunkOut() {
                if (pinnedChunkOut.IsAllocated) pinnedChunkOut.Free();
                chunkOutPtr = IntPtr.Zero;
                chunkOut = null;
            }

            public void EnsureJiebaSize(int len) {
                if (routeScore == null || routeScore.Length < len + 1) {
                    int newSize = len + 4096;
                    routeScore = new double[newSize];
                    routeNext = new int[newSize];
                    routeNode = new TrieNode[newSize];
                }
            }

            public void EnsureViterbiSize(int obsLen) {
                if (bpBuf == null || obsLen * 4 > bpBuf.Length) {
                    int newSize = obsLen + 512;
                    bpBuf = new int[newSize * 4];
                    spBuf = new int[newSize];
                }
            }
        }

        // 靜態展開版 4 狀態 Viterbi：將狀態機率保留在區域變數暫存器，零閉包、零二維陣列索引
        static void RunViterbi(HmmModel hmm, ThreadState state, char[] localInput, int start, int startPtr, int obsLen) {
            int[] routeNext = state.routeNext;
            TrieNode[] routeNode = state.routeNode;
            if (hmm == null || obsLen == 0) {
                routeNext[startPtr] = startPtr + obsLen;
                routeNode[startPtr] = null;
                return;
            }

            state.EnsureViterbiSize(obsLen);
            int[] backPath = state.bpBuf;
            int[] statesPath = state.spBuf;

            double[] emitB = hmm.emitB;
            double[] emitM = hmm.emitM;
            double[] emitE = hmm.emitE;
            double[] emitS = hmm.emitS;

            double t00 = hmm.t00, t01 = hmm.t01, t02 = hmm.t02, t03 = hmm.t03;
            double t10 = hmm.t10, t11 = hmm.t11, t12 = hmm.t12, t13 = hmm.t13;
            double t20 = hmm.t20, t21 = hmm.t21, t22 = hmm.t22, t23 = hmm.t23;
            double t30 = hmm.t30, t31 = hmm.t31, t32 = hmm.t32, t33 = hmm.t33;

            int basePos = start + startPtr;
            int firstCharCode = (int)localInput[basePos];
            double v0 = hmm.start0 + emitB[firstCharCode];
            double v1 = hmm.start1 + emitM[firstCharCode];
            double v2 = hmm.start2 + emitE[firstCharCode];
            double v3 = hmm.start3 + emitS[firstCharCode];

            for (int t = 1; t < obsLen; t++) {
                int charCode = (int)localInput[basePos + t];
                int bpBase = t * 4;

                // y = 0 (B)
                double e0 = emitB[charCode];
                double m0 = v0 + t00 + e0; int b0 = 0;
                double p = v1 + t10 + e0; if (p > m0) { m0 = p; b0 = 1; }
                p = v2 + t20 + e0; if (p > m0) { m0 = p; b0 = 2; }
                p = v3 + t30 + e0; if (p > m0) { m0 = p; b0 = 3; }
                backPath[bpBase] = b0;

                // y = 1 (M)
                double e1 = emitM[charCode];
                double m1 = v0 + t01 + e1; int b1 = 0;
                p = v1 + t11 + e1; if (p > m1) { m1 = p; b1 = 1; }
                p = v2 + t21 + e1; if (p > m1) { m1 = p; b1 = 2; }
                p = v3 + t31 + e1; if (p > m1) { m1 = p; b1 = 3; }
                backPath[bpBase + 1] = b1;

                // y = 2 (E)
                double e2 = emitE[charCode];
                double m2 = v0 + t02 + e2; int b2 = 0;
                p = v1 + t12 + e2; if (p > m2) { m2 = p; b2 = 1; }
                p = v2 + t22 + e2; if (p > m2) { m2 = p; b2 = 2; }
                p = v3 + t32 + e2; if (p > m2) { m2 = p; b2 = 3; }
                backPath[bpBase + 2] = b2;

                // y = 3 (S)
                double e3 = emitS[charCode];
                double m3 = v0 + t03 + e3; int b3 = 0;
                p = v1 + t13 + e3; if (p > m3) { m3 = p; b3 = 1; }
                p = v2 + t23 + e3; if (p > m3) { m3 = p; b3 = 2; }
                p = v3 + t33 + e3; if (p > m3) { m3 = p; b3 = 3; }
                backPath[bpBase + 3] = b3;

                v0 = m0; v1 = m1; v2 = m2; v3 = m3;
            }

            int lastState = (v2 >= v3) ? 2 : 3;
            statesPath[obsLen - 1] = lastState;
            for (int t = obsLen - 2; t >= 0; t--) {
                statesPath[t] = backPath[(t + 1) * 4 + statesPath[t + 1]];
            }

            int begin = 0;
            for (int k = 0; k < obsLen; k++) {
                int s = statesPath[k];
                if (s == 2 || s == 3) {
                    int hwLen = k - begin + 1;
                    routeNext[startPtr + begin] = startPtr + begin + hwLen;
                    routeNode[startPtr + begin] = null;
                    begin = k + 1;
                }
            }
            if (begin < obsLen) {
                routeNext[startPtr + begin] = startPtr + obsLen;
                routeNode[startPtr + begin] = null;
            }
        }

        static bool TryParseAsciiDouble(string s, int start, int len, out double result) {
            result = 0;
            if (len <= 0) return false;
            int end = start + len;
            int p = start;
            while (p < end && (s[p] == ' ' || s[p] == '\t')) p++;
            while (end > p && (s[end - 1] == ' ' || s[end - 1] == '\t')) end--;
            if (p >= end) return false;

            bool neg = false;
            if (s[p] == '-') { neg = true; p++; }
            else if (s[p] == '+') { p++; }
            if (p >= end) return false;

            long intPart = 0;
            int digits = 0;
            while (p < end) {
                char c = s[p];
                if (c >= '0' && c <= '9') {
                    if (digits < 15) intPart = intPart * 10 + (c - '0');
                    else return double.TryParse(s.Substring(start, len), out result);
                    digits++;
                    p++;
                } else break;
            }

            double val = (double)intPart;
            if (p < end && s[p] == '.') {
                p++;
                long fracPart = 0;
                double scale = 1.0;
                int fracDigits = 0;
                while (p < end) {
                    char c = s[p];
                    if (c >= '0' && c <= '9') {
                        if (fracDigits < 15) {
                            fracPart = fracPart * 10 + (c - '0');
                            scale *= 10.0;
                            fracDigits++;
                        }
                        p++;
                    } else break;
                }
                if (fracDigits > 0) val += (double)fracPart / scale;
            }

            if (p < end) {
                // 含科學記號 e/E 或特殊格式，退回標準 TryParse
                return double.TryParse(s.Substring(start, len), out result);
            }

            result = neg ? -val : val;
            return true;
        }

        static HmmModel ParseHmmModel(string rawHmmDataStr) {
            if (string.IsNullOrEmpty(rawHmmDataStr)) return null;
            try {
                HmmModel hmm = new HmmModel();
                int dataLen = rawHmmDataStr.Length;
                List<int> lineStarts = new List<int>(64);
                List<int> lineEnds = new List<int>(64);

                int pos = 0;
                while (pos <= dataLen) {
                    int nl = rawHmmDataStr.IndexOf('\n', pos);
                    int end = (nl == -1) ? dataLen : nl;
                    int contentEnd = end;
                    if (contentEnd > pos && rawHmmDataStr[contentEnd - 1] == '\r') contentEnd--;
                    lineStarts.Add(pos);
                    lineEnds.Add(contentEnd);
                    if (nl == -1) break;
                    pos = nl + 1;
                }

                int[] fileStateToInternal = { 0, 2, 1, 3 }; // 檔案順序 B,E,M,S -> 內部 B=0,M=1,E=2,S=3
                char[] fileStates = { 'B', 'E', 'M', 'S' };
                int lineCount = lineStarts.Count;

                for (int i = 0; i < lineCount; i++) {
                    int ls = lineStarts[i];
                    int le = lineEnds[i];
                    while (ls < le && char.IsWhiteSpace(rawHmmDataStr[ls])) ls++;
                    while (le > ls && char.IsWhiteSpace(rawHmmDataStr[le - 1])) le--;
                    int tLen = le - ls;
                    if (tLen == 0) continue;

                    if (tLen == 11 && string.CompareOrdinal(rawHmmDataStr, ls, "#prob_start", 0, 11) == 0 && i + 1 < lineCount) {
                        string[] vals = rawHmmDataStr.Substring(lineStarts[i + 1], lineEnds[i + 1] - lineStarts[i + 1])
                            .Trim().Split(new char[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                        for (int j = 0; j < 4 && j < vals.Length; j++) {
                            double val;
                            if (double.TryParse(vals[j], out val)) hmm.SetStart(fileStateToInternal[j], val);
                        }
                    } else if (tLen == 22 && string.CompareOrdinal(rawHmmDataStr, ls, "#prob_trans 4x4 matrix", 0, 22) == 0) {
                        for (int j = 0; j < 4; j++) {
                            if (i + 1 + j >= lineCount) break;
                            string[] row = rawHmmDataStr.Substring(lineStarts[i + 1 + j], lineEnds[i + 1 + j] - lineStarts[i + 1 + j])
                                .Trim().Split(new char[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                            for (int k = 0; k < 4 && k < row.Length; k++) {
                                double val;
                                if (double.TryParse(row[k], out val)) hmm.SetTrans(fileStateToInternal[j], fileStateToInternal[k], val);
                            }
                        }
                    } else if (tLen == 18 && string.CompareOrdinal(rawHmmDataStr, ls, "#prob_emit 4 lines", 0, 18) == 0) {
                        for (int j = 0; j < 4; j++) {
                            char stateChar = fileStates[j];
                            double[] emitArr = hmm.GetEmitArray(fileStateToInternal[j]);
                            int foundIdx = -1;
                            for (int k = i; k < lineCount; k++) {
                                int ks = lineStarts[k];
                                int ke = lineEnds[k];
                                while (ks < ke && char.IsWhiteSpace(rawHmmDataStr[ks])) ks++;
                                while (ke > ks && char.IsWhiteSpace(rawHmmDataStr[ke - 1])) ke--;
                                if (ke - ks == 2 && rawHmmDataStr[ks] == '#' && rawHmmDataStr[ks + 1] == stateChar) {
                                    foundIdx = k;
                                    break;
                                }
                            }
                            if (foundIdx != -1 && foundIdx + 1 < lineCount) {
                                int p = lineStarts[foundIdx + 1];
                                int rowEnd = lineEnds[foundIdx + 1];
                                while (p < rowEnd) {
                                    int comma = rawHmmDataStr.IndexOf(',', p, rowEnd - p);
                                    int pairEnd = (comma == -1) ? rowEnd : comma;
                                    int colon = rawHmmDataStr.IndexOf(':', p, pairEnd - p);
                                    if (colon > p && colon + 1 < pairEnd) {
                                        // 確保無第二個冒號 (與 pair.Split(':').Length == 2 一致)
                                        if (rawHmmDataStr.IndexOf(':', colon + 1, pairEnd - (colon + 1)) == -1) {
                                            double val;
                                            if (TryParseAsciiDouble(rawHmmDataStr, colon + 1, pairEnd - (colon + 1), out val)) {
                                                emitArr[rawHmmDataStr[p]] = val;
                                            }
                                        }
                                    }
                                    if (comma == -1) break;
                                    p = comma + 1;
                                }
                            }
                        }
                    }
                }
                return hmm;
            } catch {
                return null;
            }
        }

        // 平行無鎖載入結巴詞典：依首字高位移位切分條紋，確保同首字嚴格循序寫入且零競爭、零快取行偽共享
        static void LoadJiebaDictionaryStripe(
            TrieNode[] rootNodes,
            string rawJiebaDataStr,
            double logTotal,
            int workerId,
            int workerCount) {

            Dictionary<int, double> jiebaLogFreqCache = new Dictionary<int, double>(4096);
            int dataLength = rawJiebaDataStr.Length;
            int lineStart = 0;

            while (lineStart < dataLength) {
                int lineEnd = rawJiebaDataStr.IndexOf('\n', lineStart);
                if (lineEnd == -1) lineEnd = dataLength;

                int contentEnd = lineEnd;
                if (contentEnd > lineStart && rawJiebaDataStr[contentEnd - 1] == '\r') contentEnd--;

                if (contentEnd > lineStart) {
                    char firstChar = rawJiebaDataStr[lineStart];
                    if (firstChar != '#' && (workerCount <= 1 || (((firstChar >> 4) % workerCount) == workerId))) {
                        int space1 = rawJiebaDataStr.IndexOf(' ', lineStart, contentEnd - lineStart);
                        if (space1 > lineStart && space1 < contentEnd) {
                            int freqStart = space1 + 1;
                            int space2 = rawJiebaDataStr.IndexOf(' ', freqStart, contentEnd - freqStart);
                            int freqEnd = (space2 == -1) ? contentEnd : space2;

                            double logFreq;
                            if (TryGetJiebaLogFreq(
                                rawJiebaDataStr,
                                freqStart,
                                freqEnd - freqStart,
                                logTotal,
                                jiebaLogFreqCache,
                                out logFreq)) {

                                AddJiebaWord(
                                    rootNodes,
                                    rawJiebaDataStr,
                                    lineStart,
                                    space1 - lineStart,
                                    logFreq);
                            }
                        }
                    }
                }

                lineStart = lineEnd + 1;
            }
        }

        static bool TryResolveCompatChunk(
            char[] inputBuf,
            int startOffset,
            int endOffset,
            int firstDetectPos,
            out char[] compatBuf,
            out int compatReplaceCount) {

            compatBuf = null;
            compatReplaceCount = 0;

            bool anyActualReplace = false;
            int k = firstDetectPos;
            while (k < endOffset) {
                char ch = inputBuf[k];
                if (ch >= 0xF900 && ch <= 0xFAFF) {
                    if (GetFastReplacement((int)ch) != 0) {
                        anyActualReplace = true;
                        break;
                    }
                    k++;
                } else if (ch >= 0xD840 && ch <= 0xD87F && k + 1 < endOffset) {
                    char low = inputBuf[k + 1];
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        int cp = 0x10000 + (((ch - 0xD800) << 10) | (low - 0xDC00));
                        if (GetFastReplacement(cp) != 0) {
                            anyActualReplace = true;
                            break;
                        }
                        k += 2;
                    } else {
                        k++;
                    }
                } else {
                    k++;
                }
            }

            if (!anyActualReplace) return false;

            int rawLen = endOffset - startOffset;
            CharWriter cw = new CharWriter(rawLen);
            k = startOffset;
            while (k < endOffset) {
                char ch = inputBuf[k];
                int cp = (int)ch;
                int step = 1;

                if (k + 1 < endOffset && char.IsHighSurrogate(ch) && char.IsLowSurrogate(inputBuf[k + 1])) {
                    cp = char.ConvertToUtf32(ch, inputBuf[k + 1]);
                    step = 2;
                }

                int rep = GetFastReplacement(cp);
                if (rep != 0) {
                    if (rep <= 0xFFFF) cw.Append((char)rep);
                    else cw.Append(char.ConvertFromUtf32(rep));
                    compatReplaceCount++;
                } else {
                    if (step == 2) {
                        cw.Append(ch);
                        cw.Append(inputBuf[k + 1]);
                    } else {
                        cw.Append(ch);
                    }
                }
                k += step;
            }
            compatBuf = cw.ToCharArray();
            return true;
        }

        // FastCharTable 32-bit 位元封裝格式:
        //   Bit 31 = 0 (entry >= 0): 純單字無分支快速通道 -> 低 16 位=輸出字元, Bit 16=是否計次 (0/1)
        //   Bit 31 = 1, Bit 30 = 0 (Trie 單層前瞻快速過濾):
        //       Bits 0..15 = 單字 fallback 輸出字元, Bit 16 = 單字 fallback 計次 (0/1)
        //       Bits 17..29 = CompactNextMask 索引 (1..8191), 先看下一個字元是否命中 64-bit 指紋，未命中直接輸出單字免查 Trie!
        //   Bit 31 = 1, Bit 30 = 1:
        //       FAST_COMPLEX_FLAG (0xC0000000): 完整複雜路徑 (PhraseLogic / ContextLogic / 多字元替換 / 超過 8191 個根節點)
        //       FAST_COMPAT_FLAG  (0xE0000000): 相容字區段延遲觸發旗標
        const int FAST_CHANGED_BIT = 0x00010000;
        const int FAST_TRIE_ONLY_BIT = unchecked((int)0x80000000);
        const int FAST_FULL_COMPLEX_BIT = 0x40000000;
        const int FAST_COMPLEX_FLAG = unchecked((int)0xC0000000);
        const int FAST_COMPAT_FLAG = unchecked((int)0xE0000000);
        const int FAST_MASK_IDX_SHIFT = 17;
        const int FAST_MASK_IDX_MASK = 0x1FFF; // 最多支援 8191 個前瞻詞首字

        [STAThread]
        public static void Main(string[] args) {
            if (args.Length < 2) {
                Console.WriteLine("Usage: BoostCVT.exe <macroPath> <configStr>");
                return;
            }
            int replaceCount = Convert(args[0], args[1]);
            Environment.Exit(replaceCount);
        }

        public static int Convert(string macroPathOrCmd, string configStrOrMode) {
            InitializeReplaceMap();
            try {
                if (Process.GetCurrentProcess().PriorityClass != ProcessPriorityClass.High) {
                    Process.GetCurrentProcess().PriorityClass = ProcessPriorityClass.High;
                }
            } catch {
            }

            try {
                // 🌟 [讀取詞典模式] 讀取外部詞典
                if (macroPathOrCmd == "LOAD_DICT") {
                    string[] dictParams = configStrOrMode.Split('|');
                    string dictMode = dictParams[0];
                    string jseePath = dictParams.Length > 1 ? dictParams[1] : "";
                    bool needJieba = dictParams.Length > 2 && dictParams[2] == "1";
                    bool phraseExpEnabled = dictParams.Length > 3 ? dictParams[3] == "1" : true;
                    bool charactersExt = dictParams.Length > 4 && dictParams[4] == "1";

                    DateTime dictJseeDate = File.Exists(jseePath) ? File.GetLastWriteTime(jseePath) : DateTime.MinValue;

                    string exeDir = Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location);
                    string targetDictDir = Path.Combine(exeDir, "dictionary");

                    string fPhrase = "", fChar = "", fTWVariants = "", fPhraseExp = "", fException = "";
                    string fTWVariantsPhrases = "TWVariantsPhrases.txt";

                    string fJieba = "";
                    if (needJieba) {
                        string pBig = Path.Combine(targetDictDir, "dict.txt.big");
                        string pSmall = Path.Combine(targetDictDir, "jieba.dict.utf8");

                        if (dictMode == "S2T" || dictMode == "S2TE") {
                            fJieba = File.Exists(pSmall) ? "jieba.dict.utf8" : (File.Exists(pBig) ? "dict.txt.big" : "");
                        } else {
                            fJieba = File.Exists(pBig) ? "dict.txt.big" : (File.Exists(pSmall) ? "jieba.dict.utf8" : "");
                        }
                    }

                    string fUserDict = needJieba ? "user.dict.utf8" : "";
                    string fHmm = needJieba ? "hmm_model.utf8" : "";

                    if (dictMode == "T2S") { fPhrase = "TSPhrases.txt"; fChar = "TSCharacters.txt"; fTWVariants = "TWVariants.txt"; fPhraseExp = "T2SrawPhraseExpandedData.txt"; fException = "T2SrawExceptionData.txt"; fTWVariantsPhrases = "TWVariantsRevPhrases.txt"; }
                    else if (dictMode == "S2T") { fPhrase = "STPhrases.txt"; fChar = "STCharacters.txt"; fTWVariants = "TWVariants.txt"; fPhraseExp = "S2TrawPhraseExpandedData.txt"; fException = "S2TrawExceptionData.txt"; }
                    else if (dictMode == "S2TE") { fPhrase = "STPhrases.txt"; fChar = "STCharacters.txt"; fTWVariants = "TWVariants.txt"; fPhraseExp = "S2TErawPhraseExpandedData.txt"; fException = "S2TrawExceptionData.txt"; }
                    else if (dictMode == "S2TWP") { fPhrase = "TWPhrases.txt"; fPhraseExp = "S2TWPrawPhraseExpandedData.txt"; fTWVariantsPhrases = ""; }
                    else if (dictMode == "TW2SP") { fPhrase = "TWPhrasesRev.txt"; fPhraseExp = "TW2SPrawPhraseExpandedData.txt"; fTWVariantsPhrases = ""; }

                    bool hasNewerUpdate = false;

                    string[] filesToCheck = { fPhrase, fChar, fTWVariants, fPhraseExp, fException, fJieba, fUserDict, fHmm, fTWVariantsPhrases };
                    foreach (var f in filesToCheck) {
                        if (!string.IsNullOrEmpty(f)) {
                            string txtPath = Path.Combine(targetDictDir, f);
                            if (File.Exists(txtPath) && File.GetLastWriteTime(txtPath) > dictJseeDate) {
                                hasNewerUpdate = true;
                                break;
                            }
                        }
                    }

                    bool mustReadJieba = needJieba && File.Exists(Path.Combine(targetDictDir, fJieba));
                    bool mustReadUser = needJieba && File.Exists(Path.Combine(targetDictDir, fUserDict));
                    bool mustReadHmm = needJieba && File.Exists(Path.Combine(targetDictDir, fHmm));

                    if (!hasNewerUpdate && !mustReadJieba) return 0;

                    string sourceJsee = File.Exists(jseePath) ? File.ReadAllText(jseePath, Encoding.UTF8) : "";
                    JseeStructureExtractor sourceJseeExtractor = new JseeStructureExtractor(sourceJsee);

                    Func<string, string, bool, string> LoadData = (blockName, fileName, force) => {
                        if (string.IsNullOrEmpty(fileName)) return "";
                        string txtPath = Path.Combine(targetDictDir, fileName);
                        if (!File.Exists(txtPath)) return "";

                        if ((hasNewerUpdate || force) && File.GetLastWriteTime(txtPath) > dictJseeDate || force) {
                            return File.ReadAllText(txtPath, Encoding.UTF8);
                        }
                        if (!hasNewerUpdate && !force) return "";
                        if (!string.IsNullOrEmpty(sourceJsee)) return ExtractBlock(sourceJsee, blockName, sourceJseeExtractor);
                        return "";
                    };

                    string phraseData = LoadData("rawPhraseData", fPhrase, false);
                    string charData = LoadData("rawCharData", fChar, false);
                    string twVariants = LoadData("rawTWVariants", fTWVariants, false);
                    string phraseExpData = phraseExpEnabled ? LoadData("rawPhraseExpandedData", fPhraseExp, false) : "";
                    string exceptionData = LoadData("rawExceptionData", fException, false);
                    string jiebaData = LoadData("rawJiebaData", fJieba, mustReadJieba);
                    string userDictData = LoadData("rawUserDictData", fUserDict, mustReadUser);
                    string hmmData = LoadData("rawHmmData", fHmm, mustReadHmm);
                    string twVariantsPhrasesData = LoadData(dictMode == "T2S" ? "rawTWVariantsRevPhrases" : "rawTWVariantsPhrases", fTWVariantsPhrases, false);

                    if (charactersExt && !string.IsNullOrEmpty(charData)) {
                        StringBuilder cleanCharSb = new StringBuilder(charData.Length);
                        bool lastLineWasTofuRisk = false;

                        using (StringReader sr = new StringReader(charData)) {
                            string l;
                            while ((l = sr.ReadLine()) != null) {
                                string trimL = l.Trim();
                                if (trimL.StartsWith("# @tofu-risk:")) {
                                    lastLineWasTofuRisk = true;
                                    cleanCharSb.AppendLine(l);
                                    continue;
                                }
                                if (trimL.StartsWith("#")) {
                                    lastLineWasTofuRisk = false;
                                    cleanCharSb.AppendLine(l);
                                    continue;
                                }

                                string[] pts = l.Split('\t');
                                if (lastLineWasTofuRisk && pts.Length >= 2) {
                                    string key = pts[0].Trim();
                                    string[] vals = pts[1].Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);

                                    if (vals.Length > 0 && vals[0].Trim() == key) {
                                        string[] newVals = new string[vals.Length - 1];
                                        Array.Copy(vals, 1, newVals, 0, vals.Length - 1);
                                        vals = newVals;
                                    }

                                    if (vals.Length > 0) {
                                        cleanCharSb.AppendLine(key + "\t" + string.Join(" ", vals));
                                    }
                                } else {
                                    cleanCharSb.AppendLine(l);
                                }
                                lastLineWasTofuRisk = false;
                            }
                        }
                        charData = cleanCharSb.ToString();
                    }

                    string output = string.Join("|||BLOCK_SEP|||", new string[] { phraseData, charData, twVariants, phraseExpData, exceptionData, jiebaData, userDictData, hmmData, twVariantsPhrasesData });

                    try { NativeSetClipboardText(output); } catch { return 0; }
                    return 1;
                }

                // 🌟 [常規模式] 大檔轉換的核心邏輯
                string macroPath = macroPathOrCmd;
                string configStr = configStrOrMode;
                string[] parts = configStr.Split('|');

                if (parts.Length < 7) {
                    MessageBox.Show("Engine Version Mismatch!", "BoostCVT Engine", MessageBoxButtons.OK);
                    Environment.Exit(-1);
                }

                string mode = parts[0];
                bool isCtx = parts[1] == "1";
                bool isVis = parts[2] == "1";
                bool isShift = parts[3] == "1";
                bool isAlt = parts[4] == "1";
                bool isExtDict = (parts[5] == "1");

                bool isJiebaActive = parts.Length > 6 && parts[6] == "1";
                int hmmLimit = 50;
                if (parts.Length > 7) int.TryParse(parts[7], out hmmLimit);

                int threadCount = 4;
                if (parts.Length > 8) int.TryParse(parts[8], out threadCount);
                else if (parts.Length > 6 && parts.Length < 8) int.TryParse(parts[6], out threadCount);
                if (threadCount < 1) threadCount = 1;

                bool isPhraseExpActive = parts.Length > 9 ? parts[9] == "1" : true;
                bool isCharactersExtActive = parts.Length > 10 && parts[10] == "1";

                bool isS2T = mode.IndexOf("S2T") != -1;
                bool isT2S = mode.IndexOf("T2S") != -1;

                if (!File.Exists(macroPath)) {
                    MessageBox.Show("Macro file not found:\n" + macroPath, "BoostCVT Engine - File Error", MessageBoxButtons.OK);
                    Environment.Exit(-1);
                }

                string source = File.ReadAllText(macroPath, Encoding.UTF8);
                JseeStructureExtractor jseeExtractor = new JseeStructureExtractor(source);
                string baseDir = Path.GetDirectoryName(macroPath);
                DateTime jseeDate = File.GetLastWriteTime(macroPath);

                string filePhrase = "", fileChar = "", fileTWVariants = "", filePhraseExp = "", fileException = "";
                string fileTWVariantsPhrases = "TWVariantsPhrases.txt";

                string fileJieba = "";
                if (isJiebaActive) {
                    string pBig = Path.Combine(baseDir, "dictionary", "dict.txt.big");
                    string pSmall = Path.Combine(baseDir, "dictionary", "jieba.dict.utf8");

                    if (mode == "S2T" || mode == "S2TE") {
                        fileJieba = File.Exists(pSmall) ? "jieba.dict.utf8" : (File.Exists(pBig) ? "dict.txt.big" : "");
                    } else {
                        fileJieba = File.Exists(pBig) ? "dict.txt.big" : (File.Exists(pSmall) ? "jieba.dict.utf8" : "");
                    }
                }

                string fileUserDict = isJiebaActive ? "user.dict.utf8" : "";
                string fileHmm = isJiebaActive ? "hmm_model.utf8" : "";

                if (mode == "T2S") { filePhrase = "TSPhrases.txt"; fileChar = "TSCharacters.txt"; fileTWVariants = "TWVariants.txt"; filePhraseExp = "T2SrawPhraseExpandedData.txt"; fileException = "T2SrawExceptionData.txt"; fileTWVariantsPhrases = "TWVariantsRevPhrases.txt"; }
                else if (mode == "S2T") { filePhrase = "STPhrases.txt"; fileChar = "STCharacters.txt"; fileTWVariants = "TWVariants.txt"; filePhraseExp = "S2TrawPhraseExpandedData.txt"; fileException = "S2TrawExceptionData.txt"; }
                else if (mode == "S2TE") { filePhrase = "STPhrases.txt"; fileChar = "STCharacters.txt"; fileTWVariants = "TWVariants.txt"; filePhraseExp = "S2TErawPhraseExpandedData.txt"; fileException = "S2TrawExceptionData.txt"; }
                else if (mode == "S2TWP") { filePhrase = "TWPhrases.txt"; filePhraseExp = "S2TWPrawPhraseExpandedData.txt"; fileTWVariantsPhrases = ""; }
                else if (mode == "TW2SP") { filePhrase = "TWPhrasesRev.txt"; filePhraseExp = "TW2SPrawPhraseExpandedData.txt"; fileTWVariantsPhrases = ""; }

                Func<string, string, bool, string> LoadSmartBlock = (blockName, fileName, forceJieba) => {
                    if (string.IsNullOrEmpty(fileName)) return "";
                    string txtPath = Path.Combine(baseDir, "dictionary", fileName);

                    if (forceJieba && File.Exists(txtPath)) {
                        return File.ReadAllText(txtPath, Encoding.UTF8);
                    }

                    if (isExtDict && File.Exists(txtPath) && File.GetLastWriteTime(txtPath) > jseeDate) {
                        return File.ReadAllText(txtPath, Encoding.UTF8);
                    }
                    return ExtractBlock(source, blockName, jseeExtractor);
                };

                string rawTWVariantsStr = LoadSmartBlock("rawTWVariants", fileTWVariants, false);
                string rawExceptionDataStr = LoadSmartBlock("rawExceptionData", fileException, false);
                string rawPhraseExpandedDataStr = isPhraseExpActive ? LoadSmartBlock("rawPhraseExpandedData", filePhraseExp, false) : "";
                string rawPhraseDataStr = LoadSmartBlock("rawPhraseData", filePhrase, false);
                string rawCharDataStr = LoadSmartBlock("rawCharData", fileChar, false);
                string rawJiebaDataStr = LoadSmartBlock("rawJiebaData", fileJieba, isJiebaActive);
                string rawUserDictDataStr = LoadSmartBlock("rawUserDictData", fileUserDict, isJiebaActive);
                string rawHmmDataStr = LoadSmartBlock("rawHmmData", fileHmm, isJiebaActive);
                string rawTWVariantsPhrasesStr = LoadSmartBlock(mode == "T2S" ? "rawTWVariantsRevPhrases" : "rawTWVariantsPhrases", fileTWVariantsPhrases, false);

                if (string.IsNullOrEmpty(rawPhraseDataStr) && string.IsNullOrEmpty(rawCharDataStr) && (isS2T || isT2S)) {
                    MessageBox.Show("Dictionary data missing.", "BoostCVT", MessageBoxButtons.OK);
                    Environment.Exit(-1);
                }

                VisionAnchors.Clear(); VisionVocabs.Clear(); ContextLogicAnchors.Clear();
                HasCompiledContextLogic = false;
                Array.Clear(HasContextLogic, 0, HasContextLogic.Length);

                if ((isVis || isJiebaActive) && !isShift) {
                    VisionAnchors = ExtractSet(source, "VisionAnchors", jseeExtractor);
                    VisionVocabs = ExtractSet(source, "VisionVocabs", jseeExtractor);
                }

                if (isCtx && !isShift) {
                    ContextLogicAnchors = ExtractSet(source, "ContextLogicAnchors", jseeExtractor);
                }

                var finalDict = new Dictionary<string, string>(8192, StringComparer.Ordinal);
                var exceptionMap = new Dictionary<string, string>(64, StringComparer.Ordinal);
                var lockedKeys = new HashSet<string>(StringComparer.Ordinal);
                var variantMap = new Dictionary<char, char>(128);
                var twFwdMap = new Dictionary<char, char>(128);

                var twPhrasesMap = new Dictionary<string, string>(StringComparer.Ordinal);
                var reverseCharMap = new Dictionary<char, string>();

                if (!isShift && !isAlt && (isS2T || isT2S)) {
                    ParseSimpleTabLines(rawTWVariantsStr, (string k, string v) => {
                        if (k.Length > 0 && v.Length > 0) {
                            if (isS2T) variantMap[k[0]] = v[0];
                            else {
                                if (!variantMap.ContainsKey(v[0])) variantMap[v[0]] = k[0];
                                if (k[0] != v[0] && !twFwdMap.ContainsKey(k[0])) twFwdMap[k[0]] = v[0];
                            }
                        }
                    }, true);
                }

                if ((isS2T || isT2S) && !isAlt && !isShift && !string.IsNullOrEmpty(rawTWVariantsPhrasesStr)) {
                    ParseSimpleTabLines(rawTWVariantsPhrasesStr, (string k, string v) => {
                        if (k.Length > 0 && v.Length > 0) twPhrasesMap[k] = v;
                    }, true);
                }

                bool needApplyTW = isS2T && !isAlt && !isShift && variantMap.Count > 0;
                Func<string, string> applyTWVariants = (str) => {
                    if (!needApplyTW || string.IsNullOrEmpty(str)) return str;
                    bool changed = false;
                    for (int idx = 0; idx < str.Length; idx++) {
                        if (variantMap.ContainsKey(str[idx])) { changed = true; break; }
                    }
                    if (!changed) return str;
                    char[] buf = str.ToCharArray();
                    for (int idx = 0; idx < buf.Length; idx++) {
                        char mappedChar;
                        if (variantMap.TryGetValue(buf[idx], out mappedChar)) buf[idx] = mappedChar;
                    }
                    return new string(buf);
                };

                if (isCtx && !isShift) {
                    CompileContextLogic(source, mode, jseeExtractor, applyTWVariants);
                }

                if (!isShift && !string.IsNullOrEmpty(rawExceptionDataStr)) {
                    ParseSimpleTabLines(rawExceptionDataStr, (string k, string v) => {
                        exceptionMap[k] = v;
                        exceptionMap[v] = v;
                        lockedKeys.Add(k);
                        lockedKeys.Add(v);
                    }, false);
                }

                bool needReverseCharMap = isS2T && !isAlt && !isShift && twPhrasesMap.Count > 0;
                bool hasContextAnchors = isCtx && !isShift && ContextLogicAnchors.Count > 0;

                Action<string, bool, bool> parseMainData = (data, isCharFile, isLockedDict) => {
                    if (string.IsNullOrEmpty(data)) return;
                    int dataLen = data.Length;
                    int pos = 0;
                    bool lastLineWasTofuRisk = false;
                    bool checkTofu = isCharFile && isCharactersExtActive;

                    while (pos < dataLen) {
                        int lineStart = pos;
                        int lineEnd = data.IndexOf('\n', pos);
                        if (lineEnd == -1) lineEnd = dataLen;
                        int contentEnd = lineEnd;
                        if (contentEnd > lineStart && data[contentEnd - 1] == '\r') contentEnd--;

                        pos = lineEnd + 1;

                        int trimStart = lineStart;
                        while (trimStart < contentEnd && char.IsWhiteSpace(data[trimStart])) trimStart++;
                        int trimEnd = contentEnd;
                        while (trimEnd > trimStart && char.IsWhiteSpace(data[trimEnd - 1])) trimEnd--;

                        if (checkTofu) {
                            if (trimStart < trimEnd && data[trimStart] == '#') {
                                if (trimEnd - trimStart >= 13 &&
                                    string.CompareOrdinal(data, trimStart, "# @tofu-risk:", 0, 13) == 0) {
                                    lastLineWasTofuRisk = true;
                                } else {
                                    lastLineWasTofuRisk = false;
                                }
                                continue;
                            }
                            if (trimStart >= trimEnd) {
                                lastLineWasTofuRisk = false;
                                continue;
                            }
                        } else {
                            if (trimStart >= trimEnd || data[lineStart] == '#') {
                                continue;
                            }
                        }

                        int tabIdx = data.IndexOf('\t', lineStart, contentEnd - lineStart);
                        if (tabIdx == -1) {
                            lastLineWasTofuRisk = false;
                            continue;
                        }

                        int kStart = lineStart;
                        int kEnd = tabIdx;
                        while (kStart < kEnd && char.IsWhiteSpace(data[kStart])) kStart++;
                        while (kEnd > kStart && char.IsWhiteSpace(data[kEnd - 1])) kEnd--;
                        string key = data.Substring(kStart, kEnd - kStart);

                        if (hasContextAnchors && ContextLogicAnchors.Contains(key)) {
                            lastLineWasTofuRisk = false;
                            continue;
                        }

                        int nextTab = data.IndexOf('\t', tabIdx + 1, contentEnd - (tabIdx + 1));
                        int valStart = tabIdx + 1;
                        int valEnd = (nextTab == -1) ? contentEnd : nextTab;

                        string firstTarget = null;
                        string valPartForReverse = null;

                        if (checkTofu && lastLineWasTofuRisk) {
                            string valPart = data.Substring(valStart, valEnd - valStart);
                            string[] vals = valPart.Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
                            if (vals.Length > 0 && vals[0].Trim() == key) {
                                if (vals.Length == 1) {
                                    lastLineWasTofuRisk = false;
                                    continue;
                                }
                                string[] newVals = new string[vals.Length - 1];
                                Array.Copy(vals, 1, newVals, 0, vals.Length - 1);
                                vals = newVals;
                            }
                            if (vals.Length == 0) {
                                lastLineWasTofuRisk = false;
                                continue;
                            }
                            firstTarget = vals[0].Trim();
                            if (needReverseCharMap && isCharFile && key.Length == 1) {
                                valPartForReverse = string.Join(" ", vals);
                            }
                        } else {
                            if (valStart >= valEnd) {
                                lastLineWasTofuRisk = false;
                                continue;
                            }
                            int spaceIdx = data.IndexOf(' ', valStart, valEnd - valStart);
                            int ftStart = valStart;
                            int ftEnd = (spaceIdx == -1) ? valEnd : spaceIdx;
                            while (ftStart < ftEnd && char.IsWhiteSpace(data[ftStart])) ftStart++;
                            while (ftEnd > ftStart && char.IsWhiteSpace(data[ftEnd - 1])) ftEnd--;
                            firstTarget = data.Substring(ftStart, ftEnd - ftStart);
                            if (needReverseCharMap && isCharFile && key.Length == 1) {
                                valPartForReverse = data.Substring(valStart, valEnd - valStart);
                            }
                        }

                        string target;
                        if (!exceptionMap.TryGetValue(key, out target)) {
                            if (!isS2T || !twPhrasesMap.TryGetValue(firstTarget, out target)) {
                                target = applyTWVariants(firstTarget);
                            }
                        }
                        if (isLockedDict && isT2S) lockedKeys.Add(key);
                        if (!finalDict.ContainsKey(key)) finalDict[key] = target;

                        if (valPartForReverse != null && valPartForReverse.Length > 0) {
                            string[] tVals = valPartForReverse.Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
                            for (int tv = 0; tv < tVals.Length; tv++) {
                                string v = tVals[tv];
                                if (v.Length > 0) {
                                    char tChar = v[0];
                                    if (!reverseCharMap.ContainsKey(tChar)) {
                                        reverseCharMap[tChar] = key;
                                    }
                                }
                            }
                        }

                        lastLineWasTofuRisk = false;
                    }
                };

                if (!isShift) {
                    parseMainData(rawExceptionDataStr, false, true);
                    parseMainData(rawPhraseExpandedDataStr, false, true);
                }
                parseMainData(rawPhraseDataStr, false, false);
                if (mode.IndexOf("S2TWP") == -1 && mode.IndexOf("TW2SP") == -1) {
                    parseMainData(rawCharDataStr, true, false);
                }

                // 僅載入一次 PhraseLogic，並直接套用 applyTWVariants
                LoadPhraseLogic(source, jseeExtractor, applyTWVariants);

                if (needReverseCharMap && reverseCharMap.Count > 0) {
                    foreach (var kvp in twPhrasesMap) {
                        string twKey = kvp.Key;
                        string twVal = kvp.Value;
                        StringBuilder scKeySb = new StringBuilder(twKey.Length);

                        for (int idx = 0; idx < twKey.Length; idx++) {
                            char tcChar = twKey[idx];
                            string reverseChar;
                            if (reverseCharMap.TryGetValue(tcChar, out reverseChar)) {
                                scKeySb.Append(reverseChar);
                            } else {
                                char mappedChar;
                                char normChar = variantMap.TryGetValue(tcChar, out mappedChar) ? mappedChar : tcChar;
                                scKeySb.Append(reverseCharMap.TryGetValue(normChar, out reverseChar) ? reverseChar : normChar.ToString());
                            }
                        }

                        string scKey = scKeySb.ToString();
                        if (!finalDict.ContainsKey(scKey)) {
                            finalDict[scKey] = twVal;
                        }
                    }
                }

                if (isS2T && !isAlt && !isShift) {
                    foreach (var kvp in variantMap) {
                        string vK = kvp.Key.ToString();
                        if (!finalDict.ContainsKey(vK)) finalDict[vK] = kvp.Value.ToString();
                    }
                } else if (isT2S && !isAlt && !isShift) {
                    var baseTS = new Dictionary<string, string>(finalDict, StringComparer.Ordinal);
                    int maxBaseLen = 1;
                    foreach (var k in baseTS.Keys) {
                        if (k.Length > maxBaseLen) maxBaseLen = k.Length;
                    }
                    Func<string, string> applyBaseTS = (str) => {
                        StringBuilder sb = new StringBuilder(str.Length);
                        int idx = 0, n = str.Length;
                        while (idx < n) {
                            bool matched = false;
                            int tryMax = Math.Min(maxBaseLen, n - idx);
                            for (int l = tryMax; l >= 2; l--) {
                                string sub = str.Substring(idx, l);
                                string mapped;
                                if (baseTS.TryGetValue(sub, out mapped)) {
                                    sb.Append(mapped);
                                    idx += l;
                                    matched = true;
                                    break;
                                }
                            }
                            if (!matched) {
                                string ch = str[idx].ToString();
                                string mapped;
                                sb.Append(baseTS.TryGetValue(ch, out mapped) ? mapped : ch);
                                idx++;
                            }
                        }
                        return sb.ToString();
                    };
                    // 1) TWVariantsRevPhrases takes priority over baseTS
                    foreach (var kvp in twPhrasesMap) {
                        if (!lockedKeys.Contains(kvp.Key)) {
                            finalDict[kvp.Key] = applyBaseTS(kvp.Value);
                        }
                    }
                    // 2) TWVariantsRev single chars override TSCharacters (e.g. 顎->齶->腭, 鯰->鮎->鲇, 著->着, 么->幺)
                    foreach (var kvp in variantMap) {
                        if (kvp.Key != kvp.Value) {
                            string twChar = kvp.Key.ToString();
                            if (!lockedKeys.Contains(twChar)) {
                                string genericChar = kvp.Value.ToString();
                                string genericTarget;
                                finalDict[twChar] = baseTS.TryGetValue(genericChar, out genericTarget) ? genericTarget : genericChar;
                            }
                        }
                    }
                    // 3) Derived TW-variant keys for multi-char TSPhrases
                    if (twFwdMap.Count > 0) {
                        foreach (var kvp in baseTS) {
                            if (kvp.Key.Length < 2) continue;
                            bool hasTw = false;
                            char[] chars = kvp.Key.ToCharArray();
                            for (int idx = 0; idx < chars.Length; idx++) {
                                char twCh;
                                if (twFwdMap.TryGetValue(chars[idx], out twCh)) {
                                    chars[idx] = twCh;
                                    hasTw = true;
                                }
                            }
                            if (hasTw) {
                                string tk = new string(chars);
                                if (!finalDict.ContainsKey(tk)) {
                                    string exVal;
                                    finalDict[tk] = exceptionMap.TryGetValue(tk, out exVal) ? exVal : kvp.Value;
                                }
                            }
                        }
                    }
                }

                TrieNode[] rootNodes = new TrieNode[65536];
                foreach (var kvp in finalDict) AddWord(rootNodes, kvp.Key, kvp.Value);

                int fastSkipLimit = (mode == "S2TWP" || mode == "TW2SP") ? 0x21 : 0x80;
                bool ctxEnabled = isCtx && !isShift;
                bool ctxLogicEnabled = ctxEnabled && HasCompiledContextLogic;

                // 在注入 58 萬結巴詞典之前，先針對純 OpenCC 詞典建置 L2 扁平查表與 L1 前瞻遮罩！
                // 非結巴模式用於主迴圈，結巴模式用於第 2 階段單字與多字詞 Fallback（免查 100MB 結巴大 Trie！）
                int[] fastTable = null;
                int[] fastTableNoCompat = null;
                int[] jiebaOpenccTable = null;
                ulong[] compactNextMask1 = null;
                ulong[] compactNextMask2 = null;

                bool willUseJieba = isJiebaActive && !string.IsNullOrEmpty(rawJiebaDataStr);
                if (!willUseJieba) {
                    isJiebaActive = false;
                    fastTable = new int[65536];
                    fastTableNoCompat = new int[65536];
                    List<ulong> nextMask1List = new List<ulong>(512);
                    List<ulong> nextMask2List = new List<ulong>(512);
                    nextMask1List.Add(0UL);
                    nextMask2List.Add(0UL);

                    for (int c = 0; c < 65536; c++) {
                        int normalEntry;
                        if (c < fastSkipLimit) {
                            normalEntry = c;
                        } else if ((ctxEnabled && HasPhraseLogicStart[c]) || (ctxLogicEnabled && HasContextLogic[c])) {
                            normalEntry = FAST_COMPLEX_FLAG;
                        } else {
                            TrieNode rn = rootNodes[c];
                            if (rn == null) {
                                normalEntry = c;
                            } else if (rn.HasChildren) {
                                if ((rn.Value == null || rn.Value.Length == 1) && nextMask1List.Count <= FAST_MASK_IDX_MASK) {
                                    int mIdx = nextMask1List.Count;
                                    nextMask1List.Add(rn.FastMask);
                                    nextMask2List.Add(rn.FastMask2);
                                    int fallbackBits;
                                    if (rn.Value == null) {
                                        fallbackBits = c;
                                    } else {
                                        char targetCh = rn.Value[0];
                                        fallbackBits = (targetCh == (char)c) ? c : (FAST_CHANGED_BIT | (int)targetCh);
                                    }
                                    normalEntry = FAST_TRIE_ONLY_BIT | (mIdx << FAST_MASK_IDX_SHIFT) | fallbackBits;
                                } else {
                                    normalEntry = FAST_COMPLEX_FLAG;
                                }
                            } else if (rn.Value == null) {
                                normalEntry = c;
                            } else if (rn.Value.Length != 1) {
                                normalEntry = FAST_COMPLEX_FLAG;
                            } else {
                                char targetCh = rn.Value[0];
                                normalEntry = (targetCh == (char)c) ? c : (FAST_CHANGED_BIT | (int)targetCh);
                            }
                        }
                        fastTableNoCompat[c] = normalEntry;
                        bool isCompatRange = !isAlt && ((c >= 0xF900 && c <= 0xFAFF) || (c >= 0xD840 && c <= 0xD87F));
                        fastTable[c] = isCompatRange ? FAST_COMPAT_FLAG : normalEntry;
                    }

                    compactNextMask1 = nextMask1List.ToArray();
                    compactNextMask2 = nextMask2List.ToArray();
                } else {
                    // 結巴第 2 階段專用純 OpenCC 扁平查表（不跳過 ASCII 以確保與原版 Fallback 100% 一致）
                    jiebaOpenccTable = new int[65536];
                    List<ulong> nextMask1List = new List<ulong>(512);
                    List<ulong> nextMask2List = new List<ulong>(512);
                    nextMask1List.Add(0UL);
                    nextMask2List.Add(0UL);

                    for (int c = 0; c < 65536; c++) {
                        int entry;
                        TrieNode rn = rootNodes[c];
                        if (ctxLogicEnabled && HasContextLogic[c]) {
                            entry = FAST_COMPLEX_FLAG;
                        } else if (rn == null) {
                            entry = c;
                        } else if (rn.HasChildren) {
                            if ((rn.Value == null || rn.Value.Length == 1) && nextMask1List.Count <= FAST_MASK_IDX_MASK) {
                                int mIdx = nextMask1List.Count;
                                nextMask1List.Add(rn.FastMask);
                                nextMask2List.Add(rn.FastMask2);
                                int fallbackBits;
                                if (rn.Value == null) {
                                    fallbackBits = c;
                                } else {
                                    char targetCh = rn.Value[0];
                                    fallbackBits = (targetCh == (char)c) ? c : (FAST_CHANGED_BIT | (int)targetCh);
                                }
                                entry = FAST_TRIE_ONLY_BIT | (mIdx << FAST_MASK_IDX_SHIFT) | fallbackBits;
                            } else {
                                entry = FAST_COMPLEX_FLAG;
                            }
                        } else if (rn.Value == null) {
                            entry = c;
                        } else if (rn.Value.Length != 1) {
                            entry = FAST_COMPLEX_FLAG;
                        } else {
                            char targetCh = rn.Value[0];
                            entry = (targetCh == (char)c) ? c : (FAST_CHANGED_BIT | (int)targetCh);
                        }
                        jiebaOpenccTable[c] = entry;
                    }

                    compactNextMask1 = nextMask1List.ToArray();
                    compactNextMask2 = nextMask2List.ToArray();
                }

                bool[] IsAnchorStart = new bool[65536];
                foreach (string s in VisionAnchors) if (!string.IsNullOrEmpty(s)) { IsAnchorStart[s[0]] = true; AddWord(rootNodes, s, null, -18.0, 1); }
                foreach (string s in VisionVocabs) if (!string.IsNullOrEmpty(s)) { IsAnchorStart[s[0]] = true; AddWord(rootNodes, s, null, -18.0, 2); }
                foreach (string s in ContextLogicAnchors) if (!string.IsNullOrEmpty(s)) { IsAnchorStart[s[0]] = true; AddWord(rootNodes, s, null, -18.0, 4); }

                if (isJiebaActive) {
                    double logTotal = Math.Log(34732707.0);
                    int dataLength = rawJiebaDataStr.Length;
                    int loadWorkers = (dataLength >= 131072 && threadCount > 1) ? Math.Min(threadCount, 8) : 1;

                    if (loadWorkers <= 1) {
                        LoadJiebaDictionaryStripe(rootNodes, rawJiebaDataStr, logTotal, 0, 1);
                    } else {
                        System.Threading.Tasks.ParallelOptions loadOpts = new System.Threading.Tasks.ParallelOptions {
                            MaxDegreeOfParallelism = loadWorkers
                        };
                        System.Threading.Tasks.Parallel.For(0, loadWorkers, loadOpts, (int workerId) => {
                            LoadJiebaDictionaryStripe(rootNodes, rawJiebaDataStr, logTotal, workerId, loadWorkers);
                        });
                    }

                    if (!string.IsNullOrEmpty(rawUserDictDataStr)) {
                        Dictionary<int, double> userLogFreqCache = new Dictionary<int, double>(256);
                        using (StringReader r = new StringReader(rawUserDictDataStr)) {
                            string l; while ((l = r.ReadLine()) != null) {
                                l = l.Replace("\r", "");
                                if (string.IsNullOrWhiteSpace(l) || l[0] == '#') continue;
                                string[] pts = l.Split(' ');
                                if (pts.Length > 0 && !string.IsNullOrEmpty(pts[0])) {
                                    string word = pts[0];
                                    double freq = 5000;
                                    if (pts.Length >= 2) {
                                        double parsedFreq;
                                        if (double.TryParse(pts[1], out parsedFreq)) {
                                            freq = parsedFreq;
                                        }
                                    }

                                    double userLogFreq;
                                    int integerFreq = (freq > 0 && freq <= int.MaxValue) ? (int)freq : 0;
                                    if (integerFreq > 0 && freq == integerFreq) {
                                        if (!userLogFreqCache.TryGetValue(integerFreq, out userLogFreq)) {
                                            userLogFreq = Math.Log(freq) - logTotal;
                                            userLogFreqCache[integerFreq] = userLogFreq;
                                        }
                                    } else {
                                        userLogFreq = Math.Log(freq) - logTotal;
                                    }
                                    AddWord(rootNodes, word, null, userLogFreq);
                                }
                            }
                        }
                    }
                }

                HmmModel hmm = isJiebaActive ? ParseHmmModel(rawHmmDataStr) : null;

                // 平行讀取剪貼簿至 char[]
                int totalLen;
                char[] inputBuf = NativeGetClipboardChars(threadCount, out totalLen);
                if (inputBuf == null || totalLen <= 0) return 0;

                // 預先配置原生剪貼簿輸出區塊，讓多執行緒直接從 L2 快取寫入目標剪貼簿記憶體！
                IntPtr lockedOutPtr;
                IntPtr hOutMem = AllocateDirectOutputBlock(totalLen, out lockedOutPtr);
                if (hOutMem == IntPtr.Zero) return 0;

                int totalReplaceCount;
                List<int> cutsList;
                char[][] overflowChunks;
                bool anyLengthChanged;

                try {
                    ExecuteParallelConversionDirect(
                        inputBuf,
                        totalLen,
                        lockedOutPtr,
                        mode,
                        fastSkipLimit,
                        isCtx,
                        isVis,
                        isShift,
                        isAlt,
                        isJiebaActive,
                        hmmLimit,
                        threadCount,
                        rootNodes,
                        IsAnchorStart,
                        hmm,
                        fastTable,
                        fastTableNoCompat,
                        jiebaOpenccTable,
                        compactNextMask1,
                        compactNextMask2,
                        out cutsList,
                        out overflowChunks,
                        out anyLengthChanged,
                        out totalReplaceCount);
                } catch {
                    GlobalUnlock(hOutMem);
                    GlobalFree(hOutMem);
                    throw;
                }

                FinalizeDirectOutputToClipboard(
                    hOutMem,
                    lockedOutPtr,
                    totalLen,
                    cutsList,
                    overflowChunks,
                    anyLengthChanged,
                    totalReplaceCount,
                    threadCount);

                return totalReplaceCount;

            } catch (Exception ex) {
                if (macroPathOrCmd != "LOAD_DICT") {
                    MessageBox.Show("Execution Error: " + ex.Message + "\n" + ex.StackTrace);
                }
                Environment.Exit(-1);
                return 0;
            }
        }

        static void WriteChunkToNativeDirect(IntPtr dstBasePtr, int dstCharOffset, IntPtr srcPinnedPtr, int charLen) {
            if (charLen <= 0) return;
            CopyMemory(
                new IntPtr(dstBasePtr.ToInt64() + (long)dstCharOffset * 2L),
                srcPinnedPtr,
                new UIntPtr((ulong)charLen * 2UL));
        }

        static void ExecuteParallelConversionDirect(
            char[] inputBuf,
            int totalLen,
            IntPtr dstBasePtr,
            string mode,
            int fastSkipLimit,
            bool isCtx,
            bool isVis,
            bool isShift,
            bool isAlt,
            bool isJiebaActive,
            int hmmLimit,
            int threadCount,
            TrieNode[] rootNodes,
            bool[] IsAnchorStart,
            HmmModel hmm,
            int[] fastTable,
            int[] fastTableNoCompat,
            int[] jiebaOpenccTable,
            ulong[] compactNextMask1,
            ulong[] compactNextMask2,
            out List<int> cutsList,
            out char[][] overflowChunks,
            out bool anyLengthChanged,
            out int totalReplaceCount) {

            // 微型斷句隔離 (Micro-Chunking)
            int targetChunkSize = !isJiebaActive ? 262144 : 65536;
            cutsList = new List<int>((totalLen / targetChunkSize) + 4);
            cutsList.Add(0);
            int expectedPos = 0;

            while (expectedPos + targetChunkSize < totalLen) {
                int searchStart = expectedPos + targetChunkSize;
                int searchLength = Math.Min(targetChunkSize * 3, totalLen - searchStart);
                int safeCut = Array.IndexOf(inputBuf, '\n', searchStart, searchLength);

                if (safeCut != -1) {
                    cutsList.Add(safeCut + 1);
                    expectedPos = safeCut + 1;
                } else {
                    int fallbackLimit = Math.Min(totalLen - 1, expectedPos + targetChunkSize + 1024);
                    int fallbackCut = -1;
                    for (int c = expectedPos + targetChunkSize; c <= fallbackLimit; c++) {
                        if (inputBuf[c] < fastSkipLimit) {
                            fallbackCut = c;
                            break;
                        }
                    }
                    if (fallbackCut != -1) {
                        cutsList.Add(fallbackCut + 1);
                        expectedPos = fallbackCut + 1;
                    } else {
                        cutsList.Add(expectedPos + targetChunkSize);
                        expectedPos += targetChunkSize;
                    }
                }
            }
            cutsList.Add(totalLen);
            int totalChunks = cutsList.Count - 1;

            overflowChunks = new char[totalChunks][];
            int[] chunkReplaceCounts = new int[totalChunks];
            int anyOverflowFlag = 0;

            System.Threading.Tasks.ParallelOptions options = new System.Threading.Tasks.ParallelOptions {
                MaxDegreeOfParallelism = threadCount
            };

            if (isJiebaActive) {
                double DICT_BONUS_2 = 3.0;
                double DICT_BONUS_3 = 7.0;
                double DICT_BONUS_4 = 17.0;
                double PENALTY_ONE_TO_MANY = -7.0;

                double FREQ_BONUS_GODLY = 11.0;
                double FREQ_BONUS_LEGENDARY = 9.0;
                double FREQ_BONUS_EPIC = 7.0;
                double FREQ_BONUS_ELITE = 5.0;
                double FREQ_BONUS_HIGH = 3.5;
                double FREQ_BONUS_MID = 2.0;
                double FREQ_BONUS_LOW = 0.5;
                double FREQ_BONUS_FEW = 0.1;

                double PENALTY_VISION_2 = -2.5;
                double PENALTY_VISION_3 = -0.5;
                double PENALTY_CTX = -0.5;
                double BONUS_VISION_VOCAB = 15.0;

                string ONE_TO_MANY_S2T = "㐹万丑个丰了于云亘仆仇仑价仿伙余佛佣俊修借僵克党具冢冬冲凄准凌几凶出划别刮制勋千升卜占卤卷厂历厘参发只台叶叹吁吃合吊同后向吣呆周咨咸咽哄哗唇啮喂噪回团困坐坛坝坯埙堤复夫夸夹奸姜娘娴宁它家尝尸尽局岩岳巨布帘席干并幸广庵弥弦当录彩征径御志念恤恶愈愿戚扇才扎托扣折抵拐拿挂挨挽捆捍据搜摆斗斤斫旋昆暗曲札术朱朴杆杠杯杰松板极果枪柜栗核梁棱檗欲毁汇沈沾泛注浚涂涌淀游溪滟漓澄炼烟焰熏狸玩琅璇症皂矩确硷私秋种穗筑筱签糊系累纤绱绷耇胄背胜胡脏腊腌膻致舍艳芸苏苔苹范荐荡荫药获蒙蔑藤虫蚝蜡蝎表袅裥证谥谷豆象赝赞跖辟迹适郁酸采里鉴针钟钥钫钻铲链锄锫镋镎镢镰闲雕面须饥鹇洒虱湿袜";
                string ONE_TO_MANY_T2S = "么乾仝俱像儘剋劃劄勣叚吒哩喆噁噹坏堃夥崙廬彷徵戰扞擣於昇椀椏氾沈淼澂瀋瀰牴犇甦甯畫瞭礆祇祕筦箚絜綵線耑脩菉蒐薹藉蘋衹袷襬覆託訢諫諮譾讎谿貲買迺逕邨釐鉅鍊鍾鏇鑪钁開閒阪陞靦韝頫願颺餘餬餱餵驄鵰麪麴麵麼麽齧龢";

                bool[] isOneToMany = new bool[65536];
                string targetOneToManyList = (mode == "S2T" || mode == "S2TE") ? ONE_TO_MANY_S2T : ONE_TO_MANY_T2S;
                for (int idx = 0; idx < targetOneToManyList.Length; idx++) {
                    isOneToMany[targetOneToManyList[idx]] = true;
                }

                // 多執行緒平行預計算所有 Trie 節點的 JiebaBaseScore、IsValidWord，並直接把根節點的一對多懲罰併入！
                System.Threading.Tasks.Parallel.For(0, 256, options, (int block) => {
                    int rStart = block << 8;
                    int rEnd = rStart + 256;
                    for (int rootIndex = rStart; rootIndex < rEnd; rootIndex++) {
                        TrieNode rootNode = rootNodes[rootIndex];
                        if (rootNode != null) {
                            rootNode.PrepareJiebaBaseScore(
                                1,
                                isOneToMany[rootIndex] ? PENALTY_ONE_TO_MANY : 0.0,
                                DICT_BONUS_2, DICT_BONUS_3, DICT_BONUS_4,
                                FREQ_BONUS_GODLY, FREQ_BONUS_LEGENDARY, FREQ_BONUS_EPIC, FREQ_BONUS_ELITE,
                                FREQ_BONUS_HIGH, FREQ_BONUS_MID, FREQ_BONUS_LOW, FREQ_BONUS_FEW,
                                PENALTY_VISION_2, PENALTY_VISION_3, PENALTY_CTX, BONUS_VISION_VOCAB);
                        }
                    }
                });
            }

            bool ctxEnabled = isCtx && !isShift;
            bool ctxLogicEnabled = ctxEnabled && HasCompiledContextLogic;
            bool visionEnabled = isVis && !isShift;
            bool hasVisionAnchors = VisionAnchors != null && VisionAnchors.Count > 0;

            List<int> capturedCuts = cutsList;
            char[][] capturedOverflow = overflowChunks;

            System.Threading.Tasks.Parallel.For<ThreadState>(
                0,
                totalChunks,
                options,
                () => new ThreadState(),
                (int tIdx, System.Threading.Tasks.ParallelLoopState loopState, ThreadState state) => {
                    int startOffset = capturedCuts[tIdx];
                    int endOffset = capturedCuts[tIdx + 1];
                    int rawLen = endOffset - startOffset;
                    if (rawLen <= 0) return state;

                    state.EnsureChunkOut(rawLen);
                    char[] chunkOut = state.chunkOut;

                    if (isJiebaActive) {
                        char[] localInput = inputBuf;
                        int localTotalLen = totalLen;
                        int start = startOffset;
                        int len = rawLen;
                        int localReplaceCount = 0;
                        bool useOverflow = false;
                        bool compatChecked = isAlt;

                        CharWriter sb = state.sb;
                        CharWriter fbSb = state.fbSb;
                        sb.Length = 0;

                    restartJiebaChunk:
                        state.EnsureJiebaSize(len);
                        double[] routeScore = state.routeScore;
                        int[] routeNext = state.routeNext;
                        TrieNode[] routeNode = state.routeNode;

                        // 第 1 階段：Jieba DAG + DP 路由計算 (內嵌延遲相容字偵測 + 預合併根懲罰 + 展開根節點)
                        routeScore[len] = 0;
                        routeNext[len] = len;
                        routeNode[len] = null;

                        for (int idx = len - 1; idx >= 0; idx--) {
                            char firstChar = localInput[start + idx];
                            if (firstChar < fastSkipLimit) {
                                double rs = routeScore[idx + 1];
                                routeScore[idx] = rs;
                                while (idx - 1 >= 0 && localInput[start + idx - 1] < fastSkipLimit) {
                                    idx--;
                                    routeScore[idx] = rs;
                                }
                                continue;
                            }

                            if (!compatChecked && ((firstChar >= 0xF900 && firstChar <= 0xFAFF) || (firstChar >= 0xD840 && firstChar <= 0xD87F))) {
                                compatChecked = true;
                                char[] compatBuf;
                                int compatCount;
                                if (TryResolveCompatChunk(inputBuf, startOffset, endOffset, startOffset, out compatBuf, out compatCount)) {
                                    localInput = compatBuf;
                                    localTotalLen = compatBuf.Length;
                                    start = 0;
                                    len = compatBuf.Length;
                                    localReplaceCount = compatCount;
                                    useOverflow = (len != rawLen);
                                    sb.Length = 0;
                                    goto restartJiebaChunk;
                                }
                            }

                            TrieNode node = rootNodes[firstChar];
                            if (node == null) {
                                routeScore[idx] = -18.0 + routeScore[idx + 1];
                                routeNext[idx] = idx + 1;
                                routeNode[idx] = null;
                                continue;
                            }

                            // 單字根節點 (已預先合併一對多懲罰)
                            double bestScore = node.JiebaBaseScore + routeScore[idx + 1];
                            int bestNext = idx + 1;
                            TrieNode bestNode = node;

                            if (node.FastMask != 0 && idx + 1 < len) {
                                int j = idx + 1;
                                TrieNode curr = node;
                                do {
                                    char nextChar = localInput[start + j];
                                    if ((curr.FastMask & (1UL << (nextChar & 63))) == 0 ||
                                        (curr.FastMask2 & (1UL << ((nextChar >> 6) & 63))) == 0) break;
                                    TrieNode nxtNode;
                                    if (!curr.TryGetChild(nextChar, out nxtNode)) break;
                                    curr = nxtNode;
                                    if (curr.IsValidWord) {
                                        double score = curr.JiebaBaseScore + routeScore[j + 1];
                                        if (score > bestScore) {
                                            bestScore = score;
                                            bestNext = j + 1;
                                            bestNode = curr;
                                        }
                                    }
                                    j++;
                                } while (j < len && curr.FastMask != 0);
                            }

                            routeScore[idx] = bestScore;
                            routeNext[idx] = bestNext;
                            routeNode[idx] = bestNode;
                        }

                        // 第 1.5 階段：HMM 處理連續單字 (靜態展開 Viterbi，無閉包開銷)
                        int ptr = 0;
                        while (ptr < len) {
                            if (localInput[start + ptr] < fastSkipLimit) {
                                while (ptr + 3 < len && (localInput[start + ptr] | localInput[start + ptr + 1] | localInput[start + ptr + 2] | localInput[start + ptr + 3]) < fastSkipLimit) ptr += 4;
                                while (ptr < len && localInput[start + ptr] < fastSkipLimit) ptr++;
                                continue;
                            }

                            int nextPtr = routeNext[ptr];
                            int wLen = nextPtr - ptr;
                            char code = localInput[start + ptr];

                            if (wLen == 1 && code >= 0x4E00 && code <= 0x9FFF) {
                                int startPtr = ptr;
                                int endPtr = nextPtr;
                                while (endPtr < len) {
                                    int nxt = routeNext[endPtr];
                                    char endChar = localInput[start + endPtr];
                                    if (nxt - endPtr == 1 && endChar >= 0x4E00 && endChar <= 0x9FFF) {
                                        endPtr = nxt;
                                    } else {
                                        break;
                                    }
                                }

                                int obsLen = endPtr - startPtr;
                                if (obsLen > 1 && obsLen <= hmmLimit) {
                                    if (hmm != null) {
                                        RunViterbi(hmm, state, localInput, start, startPtr, obsLen);
                                    } else {
                                        routeNext[startPtr] = endPtr;
                                        routeNode[startPtr] = null;
                                    }
                                }
                                ptr = endPtr;
                            } else {
                                ptr = nextPtr;
                            }
                        }

                        // 第 2 階段：轉換輸出 (純 OpenCC 扁平查表 + 零配置直寫 Fallback + 消除重複 Trie 走訪)
                        int[] jTable = jiebaOpenccTable;
                        ulong[] jM1 = compactNextMask1;
                        ulong[] jM2 = compactNextMask2;

                        int extractIdx = 0;
                        while (extractIdx < len) {
                            char firstCharCode = localInput[start + extractIdx];
                            if (firstCharCode < fastSkipLimit) {
                                int runStart = extractIdx;
                                while (extractIdx + 3 < len && (localInput[start + extractIdx] | localInput[start + extractIdx + 1] | localInput[start + extractIdx + 2] | localInput[start + extractIdx + 3]) < fastSkipLimit) extractIdx += 4;
                                while (extractIdx < len && localInput[start + extractIdx] < fastSkipLimit) extractIdx++;
                                int runLen = extractIdx - runStart;
                                if (useOverflow) sb.Append(localInput, start + runStart, runLen);
                                else Array.Copy(localInput, start + runStart, chunkOut, runStart, runLen);
                                continue;
                            }

                            int nxt = routeNext[extractIdx];

                            if (ctxEnabled && HasPhraseLogicStart[firstCharCode]) {
                                int currentMaxThres = MaxPhraseThreshold[firstCharCode];
                                if ((nxt - extractIdx) < currentMaxThres) {
                                    string pTarget; int pLen;
                                    if (TryApplyPhraseLogic(extractIdx, start, len, localInput, localTotalLen, ref localReplaceCount, out pTarget, out pLen)) {
                                        if (useOverflow) {
                                            sb.Append(pTarget);
                                        } else if (pTarget.Length == pLen) {
                                            for (int k = 0; k < pLen; k++) chunkOut[extractIdx + k] = pTarget[k];
                                        } else {
                                            useOverflow = true;
                                            if (extractIdx > 0) sb.Append(chunkOut, 0, extractIdx);
                                            sb.Append(pTarget);
                                        }
                                        extractIdx += pLen;
                                        continue;
                                    }
                                }
                            }

                            int _wLen = nxt - extractIdx;
                            if (hasVisionAnchors && _wLen > 1 && IsAnchorStart[firstCharCode]) {
                                bool isAnchor = false;
                                TrieNode aNode = rootNodes[firstCharCode];
                                if (aNode != null) {
                                    for (int k = 1; k < _wLen; k++) {
                                        TrieNode nextN = null;
                                        if (aNode.TryGetChild(localInput[start + extractIdx + k], out nextN)) {
                                            aNode = nextN;
                                        } else {
                                            aNode = null;
                                            break;
                                        }
                                    }
                                    if (aNode != null && aNode.IsVisionAnchor) isAnchor = true;
                                }

                                if (isAnchor) {
                                    int visionIdx = extractIdx + _wLen - 1;
                                    int visionWordLen = 0;
                                    int vk = visionIdx + 1;
                                    TrieNode continuousNode = rootNodes[localInput[start + visionIdx]];

                                    while (vk < len && (vk - visionIdx) <= 8) {
                                        if (continuousNode != null) {
                                            TrieNode nextN = null;
                                            if (continuousNode.TryGetChild(localInput[start + vk], out nextN)) {
                                                continuousNode = nextN;
                                            } else {
                                                continuousNode = null;
                                            }
                                        }

                                        int currentSubLen = vk - visionIdx + 1;
                                        if (currentSubLen > 1 && continuousNode != null) {
                                            if (continuousNode.Value != null || continuousNode.IsVisionVocab || continuousNode.IsVisionAnchor) {
                                                visionWordLen = currentSubLen;
                                            }
                                        }
                                        if (continuousNode == null) break;
                                        vk++;
                                    }

                                    if (visionWordLen > 1) {
                                        bool isStable = true;
                                        int stabIdx = visionIdx + visionWordLen - 1;
                                        int sk = stabIdx + 1;
                                        TrieNode sNode = rootNodes[localInput[start + stabIdx]];

                                        while (sk < len && (sk - stabIdx) <= 8) {
                                            if (sNode != null) {
                                                TrieNode nextSN = null;
                                                if (sNode.TryGetChild(localInput[start + sk], out nextSN)) {
                                                    sNode = nextSN;
                                                    if (sNode.IsVisionVocab) {
                                                        isStable = false;
                                                        break;
                                                    }
                                                } else {
                                                    sNode = null;
                                                }
                                            }
                                            if (sNode == null) break;
                                            sk++;
                                        }

                                        if (isStable) {
                                            nxt = extractIdx + _wLen - 1;
                                        }
                                    }
                                }
                            }

                            int wordLen = nxt - extractIdx;

                            // 單字快速通道：直接查 256KB OpenCC 扁平表（免查 100MB 結巴大 Trie 與字串比對）
                            if (wordLen == 1) {
                                int jEntry = jTable[firstCharCode];
                                if ((jEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                                    char outCh = (char)jEntry;
                                    localReplaceCount += (jEntry >> 16) & 1;
                                    if (useOverflow) sb.Append(outCh);
                                    else chunkOut[extractIdx] = outCh;
                                    extractIdx = nxt;
                                    continue;
                                }

                                string singleTarget = null;
                                TrieNode node2 = rootNodes[firstCharCode];
                                if (node2 != null) {
                                    if (ctxLogicEnabled && HasContextLogic[firstCharCode]) {
                                        string logicResult = EvaluateContextLogic(firstCharCode, start + extractIdx, localInput, localTotalLen);
                                        if (logicResult != null) singleTarget = logicResult;
                                    }
                                    if (singleTarget == null && node2.Value != null) {
                                        singleTarget = node2.Value;
                                    }
                                }

                                if (singleTarget != null && (singleTarget.Length != 1 || singleTarget[0] != firstCharCode)) {
                                    localReplaceCount++;
                                    if (useOverflow) {
                                        sb.Append(singleTarget);
                                    } else if (singleTarget.Length == 1) {
                                        chunkOut[extractIdx] = singleTarget[0];
                                    } else {
                                        useOverflow = true;
                                        if (extractIdx > 0) sb.Append(chunkOut, 0, extractIdx);
                                        sb.Append(singleTarget);
                                    }
                                } else {
                                    if (useOverflow) sb.Append(firstCharCode);
                                    else chunkOut[extractIdx] = firstCharCode;
                                }
                                extractIdx = nxt;
                                continue;
                            }

                            // 多字詞通道：直接使用第 1 階段已命中的 cachedNode，若 Value==null 不再重複重走結巴大 Trie！
                            string openccTarget = null;
                            TrieNode cachedNode = (routeNext[extractIdx] == nxt) ? routeNode[extractIdx] : null;
                            if (cachedNode != null) {
                                openccTarget = cachedNode.Value;
                            } else {
                                TrieNode node2 = rootNodes[firstCharCode];
                                if (node2 != null) {
                                    TrieNode currNode = node2;
                                    for (int k = 1; k < wordLen; k++) {
                                        TrieNode nextN;
                                        if (currNode.TryGetChild(localInput[start + extractIdx + k], out nextN)) {
                                            currNode = nextN;
                                        } else {
                                            currNode = null; break;
                                        }
                                    }
                                    if (currNode != null && currNode.Value != null) openccTarget = currNode.Value;
                                }
                            }

                            if (openccTarget != null) {
                                bool isChanged = false;
                                if (openccTarget.Length != wordLen) isChanged = true;
                                else {
                                    for (int k = 0; k < wordLen; k++) {
                                        if (openccTarget[k] != localInput[start + extractIdx + k]) { isChanged = true; break; }
                                    }
                                }

                                if (isChanged) {
                                    localReplaceCount++;
                                    if (useOverflow) {
                                        sb.Append(openccTarget);
                                    } else if (openccTarget.Length == wordLen) {
                                        for (int k = 0; k < wordLen; k++) chunkOut[extractIdx + k] = openccTarget[k];
                                    } else {
                                        useOverflow = true;
                                        if (extractIdx > 0) sb.Append(chunkOut, 0, extractIdx);
                                        sb.Append(openccTarget);
                                    }
                                } else {
                                    if (useOverflow) sb.Append(localInput, start + extractIdx, wordLen);
                                    else Array.Copy(localInput, start + extractIdx, chunkOut, extractIdx, wordLen);
                                }
                                extractIdx = nxt;
                                continue;
                            }

                            // 多字詞零配置 Fallback：使用純 OpenCC 扁平查表 + L1 前瞻遮罩直寫 chunkOut（完全消滅 fbSb.ToString() 與大 Trie 誤查！）
                            int subK = 0;
                            bool wordChanged = false;
                            bool wordUseFbBuf = useOverflow;
                            if (wordUseFbBuf) fbSb.Length = 0;

                            while (subK < wordLen) {
                                int absPos = start + extractIdx + subK;
                                char ch = localInput[absPos];
                                int fEntry = jTable[ch];

                                if (fEntry >= 0) {
                                    char outCh = (char)fEntry;
                                    if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                                    if (wordUseFbBuf) fbSb.Append(outCh);
                                    else chunkOut[extractIdx + subK] = outCh;
                                    subK++;
                                    continue;
                                }

                                if ((fEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                                    if (subK + 1 >= wordLen) {
                                        char outCh = (char)fEntry;
                                        if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                                        if (wordUseFbBuf) fbSb.Append(outCh);
                                        else chunkOut[extractIdx + subK] = outCh;
                                        subK++;
                                        break;
                                    }
                                    char nextC = localInput[absPos + 1];
                                    int mIdx = (fEntry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                                    if ((jM1[mIdx] & (1UL << (nextC & 63))) == 0 ||
                                        (jM2[mIdx] & (1UL << ((nextC >> 6) & 63))) == 0) {
                                        char outCh = (char)fEntry;
                                        if ((fEntry & FAST_CHANGED_BIT) != 0) wordChanged = true;
                                        if (wordUseFbBuf) fbSb.Append(outCh);
                                        else chunkOut[extractIdx + subK] = outCh;
                                        subK++;
                                        continue;
                                    }
                                }

                                // 僅對極少數命中 OpenCC 詞組前綴或語法邏輯的字元進入完整查表
                                int longestMatchLen = 0;
                                string longestMatchTarget = null;
                                TrieNode fNode = rootNodes[ch];
                                if (fNode != null) {
                                    if (fNode.Value != null) {
                                        longestMatchLen = 1;
                                        longestMatchTarget = fNode.Value;
                                    }
                                    if (fNode.FastMask != 0 && subK + 1 < wordLen) {
                                        int scan = 1;
                                        TrieNode temp = fNode;
                                        while (subK + scan < wordLen) {
                                            char nextChar = localInput[absPos + scan];
                                            if ((temp.FastMask & (1UL << (nextChar & 63))) == 0 ||
                                                (temp.FastMask2 & (1UL << ((nextChar >> 6) & 63))) == 0) break;
                                            TrieNode nextN;
                                            if (!temp.TryGetChild(nextChar, out nextN)) break;
                                            temp = nextN;
                                            if (temp.Value != null) {
                                                longestMatchLen = scan + 1;
                                                longestMatchTarget = temp.Value;
                                            }
                                            if (temp.FastMask == 0) break;
                                            scan++;
                                        }
                                    }
                                }

                                if (longestMatchLen <= 1 && ctxLogicEnabled && HasContextLogic[ch]) {
                                    string lRes = EvaluateContextLogic(ch, absPos, localInput, localTotalLen);
                                    if (lRes != null) {
                                        longestMatchTarget = lRes;
                                        longestMatchLen = 1;
                                    }
                                }

                                int matchLen2 = longestMatchLen > 1 ? longestMatchLen : 1;
                                if (longestMatchTarget != null) {
                                    int tLen = longestMatchTarget.Length;
                                    if (!wordChanged) {
                                        if (tLen != matchLen2) wordChanged = true;
                                        else if (tLen == 1) wordChanged = (longestMatchTarget[0] != ch);
                                        else {
                                            for (int k = 0; k < tLen; k++) {
                                                if (longestMatchTarget[k] != localInput[absPos + k]) { wordChanged = true; break; }
                                            }
                                        }
                                    }

                                    if (wordUseFbBuf) {
                                        fbSb.Append(longestMatchTarget);
                                    } else if (tLen == matchLen2) {
                                        if (tLen == 1) chunkOut[extractIdx + subK] = longestMatchTarget[0];
                                        else {
                                            for (int k = 0; k < tLen; k++) chunkOut[extractIdx + subK + k] = longestMatchTarget[k];
                                        }
                                    } else {
                                        wordUseFbBuf = true;
                                        fbSb.Length = 0;
                                        if (subK > 0) fbSb.Append(chunkOut, extractIdx, subK);
                                        fbSb.Append(longestMatchTarget);
                                    }
                                } else {
                                    if (wordUseFbBuf) fbSb.Append(ch);
                                    else chunkOut[extractIdx + subK] = ch;
                                }
                                subK += matchLen2;
                            }

                            if (wordChanged) localReplaceCount++;
                            if (wordUseFbBuf) {
                                if (!useOverflow) {
                                    useOverflow = true;
                                    if (extractIdx > 0) sb.Append(chunkOut, 0, extractIdx);
                                }
                                sb.Append(fbSb);
                            }

                            extractIdx = nxt;
                        }

                        if (useOverflow) {
                            capturedOverflow[tIdx] = sb.ToCharArray();
                            Interlocked.Exchange(ref anyOverflowFlag, 1);
                        } else {
                            WriteChunkToNativeDirect(dstBasePtr, startOffset, state.chunkOutPtr, rawLen);
                        }
                        chunkReplaceCounts[tIdx] = localReplaceCount;
                        return state;
                    }

                    // =========================================================================
                    // 非結巴極速通道 (L2 扁平查表 + L1 緊湊前瞻指紋 + L2 微區塊緩衝直寫剪貼簿)
                    // =========================================================================
                    {
                        char[] localInput = inputBuf;
                        int localTotalLen = totalLen;
                        int start = startOffset;
                        int len = rawLen;
                        int localReplaceCount = 0;
                        bool useOverflow = false;
                        int[] activeFastTable = fastTable;
                        ulong[] nextM1 = compactNextMask1;
                        ulong[] nextM2 = compactNextMask2;
                        CharWriter sb = state.sb;
                        sb.Length = 0;

                        int i = 0;
                        while (i < len) {
                            char firstChar;
                            int complexEntry;

                            if (!useOverflow) {
                                int sIdx = start + i;
                                firstChar = localInput[sIdx];
                                complexEntry = activeFastTable[firstChar];
                                if (complexEntry >= 0) {
                                    chunkOut[i] = (char)complexEntry;
                                    localReplaceCount += (complexEntry >> 16);
                                    i++;
                                    sIdx++;
                                    while (i < len) {
                                        firstChar = localInput[sIdx];
                                        complexEntry = activeFastTable[firstChar];
                                        if (complexEntry < 0) break;
                                        chunkOut[i] = (char)complexEntry;
                                        localReplaceCount += (complexEntry >> 16);
                                        i++;
                                        sIdx++;
                                    }
                                    if (i >= len) break;
                                }

                                // L1 前瞻快速過濾 (97%+ 高頻詞首如「一、不、文、大、有、以」在此直接出局免查 Trie!)
                                if ((complexEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                                    int nextIdx = i + 1;
                                    if (nextIdx >= len) {
                                        chunkOut[i] = (char)complexEntry;
                                        localReplaceCount += (complexEntry >> 16) & 1;
                                        i++;
                                        break;
                                    }
                                    char nextC = localInput[sIdx + 1];
                                    int mIdx = (complexEntry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                                    if ((nextM1[mIdx] & (1UL << (nextC & 63))) == 0 ||
                                        (nextM2[mIdx] & (1UL << ((nextC >> 6) & 63))) == 0) {
                                        chunkOut[i] = (char)complexEntry;
                                        localReplaceCount += (complexEntry >> 16) & 1;
                                        i++;
                                        continue;
                                    }
                                }
                            } else {
                                firstChar = localInput[start + i];
                                complexEntry = activeFastTable[firstChar];
                                if (complexEntry >= 0) {
                                    sb.Append((char)complexEntry);
                                    localReplaceCount += (complexEntry >> 16);
                                    i++;
                                    continue;
                                }
                                if ((complexEntry & FAST_FULL_COMPLEX_BIT) == 0) {
                                    int nextIdx = i + 1;
                                    if (nextIdx >= len) {
                                        sb.Append((char)complexEntry);
                                        localReplaceCount += (complexEntry >> 16) & 1;
                                        i++;
                                        break;
                                    }
                                    char nextC = localInput[start + nextIdx];
                                    int mIdx = (complexEntry >> FAST_MASK_IDX_SHIFT) & FAST_MASK_IDX_MASK;
                                    if ((nextM1[mIdx] & (1UL << (nextC & 63))) == 0 ||
                                        (nextM2[mIdx] & (1UL << ((nextC >> 6) & 63))) == 0) {
                                        sb.Append((char)complexEntry);
                                        localReplaceCount += (complexEntry >> 16) & 1;
                                        i++;
                                        continue;
                                    }
                                }
                            }

                            // 偵測相容字 (延遲觸發，省去 99.9% 區塊的全檔預掃描)
                            if (complexEntry == FAST_COMPAT_FLAG) {
                                activeFastTable = fastTableNoCompat;
                                char[] compatBuf;
                                int compatCount;
                                if (TryResolveCompatChunk(inputBuf, startOffset, endOffset, startOffset + i, out compatBuf, out compatCount)) {
                                    localInput = compatBuf;
                                    localTotalLen = compatBuf.Length;
                                    start = 0;
                                    len = compatBuf.Length;
                                    localReplaceCount = compatCount;
                                    useOverflow = (len != rawLen);
                                    sb.Length = 0;
                                    i = 0;
                                    continue;
                                }
                                complexEntry = activeFastTable[firstChar];
                                if (complexEntry >= 0) {
                                    if (useOverflow) sb.Append((char)complexEntry);
                                    else chunkOut[i] = (char)complexEntry;
                                    localReplaceCount += (complexEntry >> 16);
                                    i++;
                                    continue;
                                }
                            }

                            // 完整複雜路徑 (Trie 多字詞 / PhraseLogic / VisionLogic / ContextLogic / 多字元替換)
                            TrieNode node = rootNodes[firstChar];
                            int longestMatchLen = 0;
                            string longestMatchTarget = null;

                            if (node != null) {
                                if (node.Value != null) {
                                    longestMatchLen = 1;
                                    longestMatchTarget = node.Value;
                                }
                                if (node.FastMask != 0) {
                                    int j = i + 1;
                                    TrieNode curr = node;
                                    while (j < len) {
                                        char nextChar = localInput[start + j];
                                        if ((curr.FastMask & (1UL << (nextChar & 63))) == 0 ||
                                            (curr.FastMask2 & (1UL << ((nextChar >> 6) & 63))) == 0) break;
                                        TrieNode nextNode;
                                        if (!curr.TryGetChild(nextChar, out nextNode)) break;
                                        curr = nextNode;
                                        if (curr.Value != null) {
                                            longestMatchLen = j - i + 1;
                                            longestMatchTarget = curr.Value;
                                        }
                                        if (curr.FastMask == 0) break;
                                        j++;
                                    }
                                }
                            }

                            // 檢查 PhraseLogic
                            if (ctxEnabled && HasPhraseLogicStart[firstChar]) {
                                int currentMaxThres = MaxPhraseThreshold[firstChar];
                                if (longestMatchLen < currentMaxThres) {
                                    string pTarget; int pLen;
                                    if (TryApplyPhraseLogic(i, start, len, localInput, localTotalLen, ref localReplaceCount, out pTarget, out pLen)) {
                                        if (useOverflow) {
                                            sb.Append(pTarget);
                                        } else if (pTarget.Length == pLen) {
                                            if (pLen == 1) chunkOut[i] = pTarget[0];
                                            else {
                                                for (int k = 0; k < pLen; k++) chunkOut[i + k] = pTarget[k];
                                            }
                                        } else {
                                            useOverflow = true;
                                            if (i > 0) sb.Append(chunkOut, 0, i);
                                            sb.Append(pTarget);
                                        }
                                        i += pLen;
                                        continue;
                                    }
                                }
                            }

                            // 🔭 視界邏輯
                            if (visionEnabled && longestMatchLen > 1 && IsAnchorStart[firstChar]) {
                                int foundALen = 0;
                                TrieNode aN = rootNodes[firstChar];
                                if (aN != null) {
                                    if (aN.IsVisionAnchor) foundALen = 1;
                                    for (int k = 1; k < longestMatchLen; k++) {
                                        if (aN.TryGetChild(localInput[start + i + k], out aN)) {
                                            if (aN.IsVisionAnchor) foundALen = k + 1;
                                        } else break;
                                    }
                                }

                                if (foundALen > 1 && longestMatchLen >= 4 && longestMatchLen > foundALen) foundALen = 0;

                                if (foundALen > 1) {
                                    int vIdx = i + foundALen - 1;
                                    int vWordLen = 0;
                                    int vk = vIdx + 1;
                                    TrieNode vN = rootNodes[localInput[start + vIdx]];

                                    while (vk < len) {
                                        if (vN != null) {
                                            TrieNode nextVN;
                                            if (vN.TryGetChild(localInput[start + vk], out nextVN)) vN = nextVN; else vN = null;
                                        } else vN = null;

                                        int currentSubLen = vk - vIdx + 1;
                                        if (vN != null && ((vN.Value != null) || vN.IsVisionVocab)) vWordLen = currentSubLen;
                                        if (vN == null && currentSubLen > 6) break;
                                        vk++;
                                    }

                                    if (vWordLen > 0) {
                                        bool stable = true;
                                        int dIdx = vIdx + vWordLen - 1;
                                        int dk = dIdx + 1;
                                        TrieNode dN = rootNodes[localInput[start + dIdx]];

                                        while (dk < len) {
                                            if (dN != null) {
                                                TrieNode nextDN;
                                                if (dN.TryGetChild(localInput[start + dk], out nextDN)) dN = nextDN; else dN = null;
                                            } else dN = null;

                                            int currentSubLen = dk - dIdx + 1;
                                            if (dN != null && ((dN.Value != null) || dN.IsVisionVocab)) { stable = false; break; }
                                            if (dN == null && currentSubLen > 6) break;
                                            dk++;
                                        }

                                        if (stable) {
                                            int bLen = 1;
                                            TrieNode bN = rootNodes[firstChar];
                                            if (bN != null) {
                                                for (int k = 1; k < foundALen - 1; k++) {
                                                    if (bN.TryGetChild(localInput[start + i + k], out bN)) {
                                                        if (bN.IsVisionAnchor) bLen = k + 1;
                                                    } else break;
                                                }
                                            }

                                            longestMatchLen = bLen < 2 ? 1 : bLen;
                                            TrieNode tN = rootNodes[firstChar];
                                            for (int k = 1; k < longestMatchLen; k++) {
                                                if (tN.TryGetChild(localInput[start + i + k], out tN)) { } else { tN = null; break; }
                                            }
                                            longestMatchTarget = tN != null ? tN.Value : null;
                                        }
                                    }
                                }
                            }

                            // ⚓ 語法邏輯
                            if (ctxLogicEnabled && longestMatchLen <= 1 && HasContextLogic[firstChar]) {
                                string lRes = EvaluateContextLogic(firstChar, start + i, localInput, localTotalLen);
                                if (lRes != null) {
                                    longestMatchTarget = lRes;
                                    longestMatchLen = 1;
                                }
                            }

                            if (longestMatchTarget != null) {
                                int matchLen = longestMatchLen < 1 ? 1 : longestMatchLen;
                                int targetLen = longestMatchTarget.Length;
                                bool isChanged = false;

                                if (targetLen != matchLen) {
                                    isChanged = true;
                                } else if (targetLen == 1) {
                                    isChanged = longestMatchTarget[0] != firstChar;
                                } else {
                                    for (int k = 0; k < targetLen; k++) {
                                        if (longestMatchTarget[k] != localInput[start + i + k]) {
                                            isChanged = true;
                                            break;
                                        }
                                    }
                                }

                                if (isChanged) {
                                    localReplaceCount++;
                                    if (useOverflow) {
                                        sb.Append(longestMatchTarget);
                                    } else if (targetLen == matchLen) {
                                        if (targetLen == 1) {
                                            chunkOut[i] = longestMatchTarget[0];
                                        } else {
                                            for (int k = 0; k < targetLen; k++) chunkOut[i + k] = longestMatchTarget[k];
                                        }
                                    } else {
                                        useOverflow = true;
                                        if (i > 0) sb.Append(chunkOut, 0, i);
                                        sb.Append(longestMatchTarget);
                                    }
                                } else {
                                    if (useOverflow) {
                                        sb.Append(localInput, start + i, matchLen);
                                    } else if (matchLen == 1) {
                                        chunkOut[i] = firstChar;
                                    } else {
                                        for (int k = 0; k < matchLen; k++) chunkOut[i + k] = localInput[start + i + k];
                                    }
                                }
                                i += matchLen;
                            } else {
                                if (useOverflow) sb.Append(firstChar);
                                else chunkOut[i] = firstChar;
                                i++;
                            }
                        }

                        if (useOverflow) {
                            capturedOverflow[tIdx] = sb.ToCharArray();
                            Interlocked.Exchange(ref anyOverflowFlag, 1);
                        } else {
                            WriteChunkToNativeDirect(dstBasePtr, startOffset, state.chunkOutPtr, rawLen);
                        }
                        chunkReplaceCounts[tIdx] = localReplaceCount;
                        return state;
                    }
                },
                (ThreadState state) => {
                    if (state != null) {
                        if (state.sb != null) state.sb.Length = 0;
                        if (state.fbSb != null) state.fbSb.Length = 0;
                        state.ReleaseChunkOut();
                    }
                }
            );

            totalReplaceCount = 0;
            for (int idx = 0; idx < chunkReplaceCounts.Length; idx++) {
                totalReplaceCount += chunkReplaceCounts[idx];
            }
            anyLengthChanged = (anyOverflowFlag != 0);
        }

        static void ParseSimpleTabLines(string data, Action<string, string> onPair, bool firstSpaceTokenOnly) {
            if (string.IsNullOrEmpty(data)) return;
            int dataLen = data.Length;
            int pos = 0;
            while (pos < dataLen) {
                int lineEnd = data.IndexOf('\n', pos);
                if (lineEnd == -1) lineEnd = dataLen;
                int contentEnd = lineEnd;
                if (contentEnd > pos && data[contentEnd - 1] == '\r') contentEnd--;

                int lineStart = pos;
                pos = lineEnd + 1;

                int tStart = lineStart;
                while (tStart < contentEnd && char.IsWhiteSpace(data[tStart])) tStart++;
                if (tStart >= contentEnd || data[lineStart] == '#') continue;

                int tabIdx = data.IndexOf('\t', lineStart, contentEnd - lineStart);
                if (tabIdx == -1) continue;

                int kStart = lineStart;
                int kEnd = tabIdx;
                while (kStart < kEnd && char.IsWhiteSpace(data[kStart])) kStart++;
                while (kEnd > kStart && char.IsWhiteSpace(data[kEnd - 1])) kEnd--;

                int nextTab = data.IndexOf('\t', tabIdx + 1, contentEnd - (tabIdx + 1));
                int vStart = tabIdx + 1;
                int vEnd = (nextTab == -1) ? contentEnd : nextTab;
                if (firstSpaceTokenOnly) {
                    int spaceIdx = data.IndexOf(' ', vStart, vEnd - vStart);
                    if (spaceIdx != -1) vEnd = spaceIdx;
                }
                while (vStart < vEnd && char.IsWhiteSpace(data[vStart])) vStart++;
                while (vEnd > vStart && char.IsWhiteSpace(data[vEnd - 1])) vEnd--;

                if (kEnd > kStart && vEnd > vStart) {
                    onPair(data.Substring(kStart, kEnd - kStart), data.Substring(vStart, vEnd - vStart));
                }
            }
        }

        // 微型規則解譯器
        static void CompileContextLogic(string jsSource, string mode, JseeStructureExtractor extractor, Func<string, string> applyTWVariants) {
            FastContextRules.Clear();
            Array.Clear(FastContextRuleArray, 0, FastContextRuleArray.Length);
            Array.Clear(HasContextLogic, 0, HasContextLogic.Length);
            Sn2Set.Clear();
            Sn2FirstMask1 = 0;
            Sn2FirstMask2 = 0;
            HasCompiledContextLogic = false;

            string mVal;
            if (!extractor.TryGetConstString("m", out mVal)) {
                Match legacyM = Regex.Match(jsSource, @"const\s+m\s*=\s*[""'](.*?)[""'];");
                mVal = legacyM.Success ? legacyM.Groups[1].Value : "";
            }

            string sn2Value;
            if (!extractor.TryGetConstString("sn2", out sn2Value)) {
                Match legacySn2 = Regex.Match(jsSource, @"const\s+sn2\s*=\s*[""'](.*?)[""'];");
                sn2Value = legacySn2.Success ? legacySn2.Groups[1].Value : "";
            }
            if (!string.IsNullOrEmpty(sn2Value)) {
                string[] sn2Words = sn2Value.Split(new char[] { '|' }, StringSplitOptions.RemoveEmptyEntries);
                foreach (string w in sn2Words) {
                    if (w.Length == 2) {
                        Sn2Set.Add(((uint)w[0] << 16) | w[1]);
                        Sn2FirstMask1 |= 1UL << (w[0] & 63);
                        Sn2FirstMask2 |= 1UL << ((w[0] >> 6) & 63);
                    }
                }
            }

            string contextSource;
            if (!extractor.TryGetConstObjectBody("ContextLogicData", out contextSource)) {
                contextSource = jsSource;
            }

            var entryMatches = Regex.Matches(contextSource, @"[""']?(?<id>0x[0-9A-Fa-f]+|[^""'\s\[\]:,])[""']?\s*:\s*\[(?<rules>.*?)\]\s*(?=[,}])", RegexOptions.Singleline);

            foreach (Match entry in entryMatches) {
                string idStr = entry.Groups["id"].Value;
                char anchorChar = idStr.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ?
                                  (char)System.Convert.ToInt32(idStr.Substring(2), 16) : idStr[0];
                string rulesRaw = entry.Groups["rules"].Value;

                var ruleMatches = Regex.Matches(rulesRaw, @"[""'](?<rule>[^""']+)[""']");
                List<ContextRule> orderedRules = new List<ContextRule>();

                foreach (Match rm in ruleMatches) {
                    string line = rm.Groups["rule"].Value.Trim();
                    if (string.IsNullOrEmpty(line)) continue;

                    int arrowIdx = line.IndexOf("=>");
                    if (arrowIdx == -1) continue;

                    string conditionPart = line.Substring(0, arrowIdx).Trim();
                    string targetPart = line.Substring(arrowIdx + 2).Trim();

                    ContextRule rule = new ContextRule();
                    rule.Target = applyTWVariants(targetPart);

                    if (conditionPart.StartsWith("default")) {
                        orderedRules.Add(rule);
                        continue;
                    }

                    string[] condParts = conditionPart.Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
                    foreach (string condStr in condParts) {
                        ContextCondition cond = new ContextCondition();
                        string temp = condStr.Trim();

                        if (temp.StartsWith("!")) { cond.IsExclude = true; temp = temp.Substring(1); }

                        int colonIdx = temp.IndexOf(':');
                        if (colonIdx == -1) continue;

                        string offsetStr = temp.Substring(0, colonIdx).Trim();
                        cond.CharSet = temp.Substring(colonIdx + 1).Trim();

                        if (offsetStr.StartsWith("+")) offsetStr = offsetStr.Substring(1);
                        int.TryParse(offsetStr, out cond.Offset);

                        if (cond.CharSet == "@sn2") {
                            cond.IsSn2 = true;
                        } else {
                            cond.CharSet = cond.CharSet.Replace("@m", mVal).Replace("@s", " \r\n");
                        }

                        cond.CompileMatcher();
                        rule.Conditions.Add(cond);
                    }

                    if (rule.Conditions.Count > 1) {
                        rule.Conditions.Sort((ContextCondition a, ContextCondition b) => {
                            if (a.IsExclude != b.IsExclude) return a.IsExclude ? 1 : -1;
                            int la = a.IsSn2 ? 100 : (a.CharSet != null ? a.CharSet.Length : 0);
                            int lb = b.IsSn2 ? 100 : (b.CharSet != null ? b.CharSet.Length : 0);
                            return la.CompareTo(lb);
                        });
                    }

                    orderedRules.Add(rule);
                }

                if (orderedRules.Count > 0) {
                    ContextRule[] ruleArray = orderedRules.ToArray();
                    for (int rr = 0; rr < ruleArray.Length; rr++) {
                        ruleArray[rr].ConditionArray = ruleArray[rr].Conditions.ToArray();
                    }
                    FastContextRules[anchorChar] = orderedRules;
                    FastContextRuleArray[anchorChar] = ruleArray;
                    HasContextLogic[anchorChar] = true;
                    HasCompiledContextLogic = true;
                }
            }
        }

        static bool TryGetJiebaLogFreq(
            string source,
            int start,
            int length,
            double logTotal,
            Dictionary<int, double> cache,
            out double logFreq) {

            logFreq = 0;
            if (length <= 0) return false;

            int value = 0;
            bool isInteger = true;
            for (int i = 0; i < length; i++) {
                char c = source[start + i];
                if (c < '0' || c > '9') {
                    isInteger = false;
                    break;
                }

                int digit = c - '0';
                if (value > (int.MaxValue - digit) / 10) {
                    isInteger = false;
                    break;
                }
                value = value * 10 + digit;
            }

            if (isInteger && value > 0) {
                if (!cache.TryGetValue(value, out logFreq)) {
                    logFreq = Math.Log((double)value) - logTotal;
                    cache[value] = logFreq;
                }
                return true;
            }

            string freqText = source.Substring(start, length);
            double frequency;
            if (!double.TryParse(freqText, out frequency)) return false;
            logFreq = Math.Log(frequency) - logTotal;
            return true;
        }

        static void AddJiebaWord(
            TrieNode[] roots,
            string source,
            int wordStart,
            int wordLength,
            double logFreq) {

            if (wordLength <= 0) return;

            char firstChar = source[wordStart];
            if (roots[firstChar] == null) roots[firstChar] = new TrieNode();
            TrieNode current = roots[firstChar];

            int wordEnd = wordStart + wordLength;
            for (int i = wordStart + 1; i < wordEnd; i++) {
                char c = source[i];
                current.FastMask |= 1UL << (c & 63);
                current.FastMask2 |= 1UL << ((c >> 6) & 63);
                current = current.GetOrAddChild(c);
            }

            current.LogFreq = logFreq;
        }

        static void AddWord(TrieNode[] roots, string k, string v, double logFreq = -18.0, byte flag = 0) {
            if (string.IsNullOrEmpty(k)) return;
            char f = k[0]; if (roots[f] == null) roots[f] = new TrieNode();
            TrieNode c = roots[f];
            for (int i = 1; i < k.Length; i++) {
                char nextChar = k[i];
                c.FastMask |= 1UL << (nextChar & 63);
                c.FastMask2 |= 1UL << ((nextChar >> 6) & 63);
                c = c.GetOrAddChild(nextChar);
            }
            if (v != null) {
                c.Value = v;
            }
            if (logFreq != -18.0) c.LogFreq = logFreq;

            if ((flag & 1) != 0) c.IsVisionAnchor = true;
            if ((flag & 2) != 0) c.IsVisionVocab = true;
            if ((flag & 4) != 0) c.IsContextAnchor = true;
        }

        static string ExtractBlock(string src, string name, JseeStructureExtractor extractor) {
            string value;
            if (extractor.TryGetConstTemplate(name, out value)) return value;
            Match legacyMatch = Regex.Match(src, name + @"\s*=\s*[`](?<c>[\s\S]*?)[`]", RegexOptions.Singleline);
            return legacyMatch.Success ? legacyMatch.Groups["c"].Value : "";
        }

        static HashSet<string> ExtractSet(string src, string name, JseeStructureExtractor extractor) {
            var set = new HashSet<string>(StringComparer.Ordinal);
            string body;
            if (!extractor.TryGetConstSetBody(name, out body)) {
                Match legacyMatch = Regex.Match(src, name + @"\s*=\s*new\s*Set\(\[\s*(.*?)\s*\]\)", RegexOptions.Singleline);
                if (!legacyMatch.Success) return set;
                body = legacyMatch.Groups[1].Value;
            }
            foreach (Match item in Regex.Matches(body, @"""(.*?)""|'(.*?)'")) {
                set.Add(item.Groups[1].Value + item.Groups[2].Value);
            }
            return set;
        }
    }
}
