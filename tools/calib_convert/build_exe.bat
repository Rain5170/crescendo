@echo off
rem =====================================================================
rem  build_exe.bat —— 一键打包 convert_calibration.py 为单文件 exe
rem  前提：已安装 Python 3 与 PyInstaller（pip install pyinstaller）
rem =====================================================================
setlocal
chcp 65001 >nul

cd /d "%~dp0"

echo [1/3] 检查 python ...
python --version >nul 2>&1
if errorlevel 1 (
    echo [错误] 未找到 python，请先安装 Python 3 并加入 PATH。
    goto :eof
)

echo [2/3] 检查 pyinstaller ...
python -m PyInstaller --version >nul 2>&1
if errorlevel 1 (
    echo [提示] 未检测到 PyInstaller，正在尝试安装 ...
    python -m pip install pyinstaller
    if errorlevel 1 (
        echo [错误] PyInstaller 安装失败，请手动执行：python -m pip install pyinstaller
        goto :eof
    )
)

echo [3/3] 开始打包 ...
python -m PyInstaller --onefile --name convert_calibration --console --clean convert_calibration.py
if errorlevel 1 (
    echo.
    echo [错误] 打包失败。
    echo 回退方案：无需打包，直接双击或用 python 运行：
    echo     python convert_calibration.py INPUT
    goto :eof
)

echo.
echo 打包完成：dist\convert_calibration.exe
echo 用法示例：
echo     dist\convert_calibration.exe samples\autoeq_ParametricEQ.txt
echo     dist\convert_calibration.exe --demo
echo.
echo 提示：若只需在装有 Python 的机器上使用，可跳过打包，直接运行：
echo     python convert_calibration.py INPUT

endlocal
