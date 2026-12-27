"use strict";

const words = {
  pages:["主导航","Pages"], studio:["转换器","Studio"], gallery:["示例图库","Gallery"], guide:["使用指南","Guide"],
  headline:["像素小极了","How tiny can you go?"],
  lead:["把照片和插画变成像素画。几格还能认出它？","Turn a picture into pixel art. See which details survive as you shrink it."],
  upload:["选择图片","Open image"], drop:["也可以拖入或粘贴图片","Drop or paste an image"],
  original:["原图","Original"], result:["结果","Result"],
  edge:["画布边长","Grid size"], less:["减少一格","One less"], more:["增加一格","One more"],
  presets:["常用边长","Quick sizes"], format:["选择下载格式","Choose a download format"],
  expand:["放大查看","Enlarge"],
  preparing:["正在本机准备图片…","Preparing the image on this device…"],
  remove:["去除纯色背景","Remove plain background"], grid:["网格","Grid"],
  backdrop:["预览底色","Preview background"], paper:["米白色","Ivory"], night:["深灰色","Charcoal"], checker:["透明棋盘","Checkerboard"],
  try:["换张图试试","Try another"], mine:["我的图片","My image"], compare:["对比更多尺寸","Compare more sizes"],
  privacy:["图片只在你的浏览器里处理，不会上传。","Your pictures stay in this browser. Nothing is uploaded."],
  release:["松开鼠标打开图片","Drop the image to open it"],
  png:["下载 PNG","Save PNG"], json:["下载 JSON","Save JSON"], sheet:["下载对照图","Save comparison"],
  large:["放大 PNG","Enlarged PNG"], native:["原尺寸 PNG","Native PNG"], data:["像素数据","Indexed JSON"], pair:["原图与结果","Before and after"],
  crop:["裁剪原图","Crop image"], chooseArea:["拖出想保留的区域，再应用裁剪。","Drag a rectangle over the subject, then apply the crop."],
  apply:["应用裁剪","Apply crop"], restore:["还原整图","Restore full image"], close:["关闭","Close"], copy:["复制示例","Copy example"], copied:["已复制代码","Code copied"],
  error:["无法打开这张图片。请使用有效的 PNG、JPEG、WebP、BMP、GIF 或 AVIF。","Cannot open this image. Try a PNG, JPEG, WebP, BMP, GIF or AVIF."],
  limit:["请选择 20 MB 以内、最长边不超过 16,384 像素、总计不超过 3,200 万像素的图片。","Choose an image up to 20 MB, 16,384 pixels per side and 32 megapixels."],
  failed:["像素转换未完成。请重新选择图片，或刷新页面再试。","The image could not be processed. Choose another file or reload the page."],
  empty:["这张图没有可见的像素，请换一张。","This image has no visible pixels. Try another one."],
  tooSmall:["请框选更大的区域。","Choose a larger area."],
  noCopy:["请选中示例代码并手动复制。","Select the example and copy it manually."],
  galleryTitle:["一张原图，四种尺寸","One image, four sizes"],
  galleryLead:["每行从相同的原图出发。点任意尺寸，回到转换器继续调整。","Each row starts with the same image. Choose a size to open it in the studio."],
  use:["试用","Try it"], generated:["AI 生成","AI-generated"], codeArt:["程序绘制","Drawn in code"],
  credits:["摄影作品 Chelsea 和咖啡时光采用 CC0，分别来自 Stefan van der Walt 和 Rachel Michetti（Pikolo Espresso Bar）。小熊猫等六张合成图由 OpenAI ImageGen 生成，缆车由代码绘制。","Chelsea by Stefan van der Walt and Coffee by Rachel Michetti, courtesy of Pikolo Espresso Bar, are CC0 photographs. Six images were generated with OpenAI ImageGen. The cable car is drawn in code."],
  guideTitle:["从一张图开始","Start with an image"],
  guideLead:["在浏览器里使用，也可以把同一个转换核心接进自己的项目。","Use the studio or bring the same engine to your own project."],
  code:["下载核心源码","Get the source"],
  sources:["图片来源","Credits"], notices:["第三方许可","Licenses"],
  pixels:["实色格","filled cells"], colors:["色","colors"], selection:["裁剪选区","Crop selection"]
};

const notes = [
  [["先选一张图","Choose a picture"],["选择图片、拖入文件或直接粘贴。照片里的主体太小时，点原图旁的裁剪图标，只保留想画的部分。动图只读取第一帧。","Open, drop or paste an image. If the subject looks too small, use the crop button on the original. Animated files use the first frame."]],
  [["用一把滑杆找尺寸","Find the smallest useful grid"],["左边是原图，右边是像素画。拖动滑杆在 1 到 64 格间调整，或点 3、5、8、12、15、20、25 等快捷尺寸。画布边长包括透明位置。极小的格子里，细线、眼神和浅色纹理都可能消失。","Keep the original in view as you slide from 1 to 64 cells per side. Tap a preset to jump to a size. Transparent cells count toward the dimensions. Fine lines, light reflections and textures can disappear as you go smaller."]],
  [["原图里的颜色如何保留？","Where do the colors come from?"],["转换器观察颜色的分布、轮廓和局部明暗。小画布优先保留主要色块，有空间时再表现小反光。全彩输出不限定色数。程序不认识画面里的人物，也不会根据名字补画。","The engine measures color distribution, contours and local contrast. Small grids favor large patches of color. When space permits, a reflection inside a dark patch can survive. There is no color limit or object recognition."]],
  [["透明底和下载","Background and export"],["去背只处理与边缘相连的近似纯色。若主体被误删，关掉这个选项。预览底色和网格不会写进像素 PNG。放大图按整数倍放大，原尺寸图保留真实格数。JSON 保存实际用色和每格索引，−1 代表透明。","Only near-uniform backgrounds connected to the border are removed. Turn the option off if needed. Preview grids and backdrops stay out of exported pixel PNGs. Save the exact pixels, an integer enlargement or a JSON grid with −1 for empty cells."]]
];

const snippets = {
  python: 'from PIL import Image\nfrom teeny_tiny_pixels import pixelate\n\nwith Image.open("photo.png") as photo:\n    grid = pixelate(photo, size=30)\n\ngrid.to_image(scale=20).save("preview.png")',
  js: 'const core = await TeenyTinyPixels.create(\n  "pixels.wasm"\n);\nconst image = ctx.getImageData(0, 0, w, h);\nconst grid = core.pixelate(image.data, w, h, {\n  size: 30\n});\nconst result = new ImageData(grid.rgba, 30, 30);\noutput.putImageData(result, 0, 0);',
  cli: 'teeny-tiny-pixels photo.png tiny.png --size 30\nteeny-tiny-pixels photo.png preview.png --scale 20'
};

const setup = {
  python:["解压源码包，在根目录运行 python -m pip install . 后执行示例。需要 Python 3.10 以上及 C++17 编译器。","Unzip the source. Run python -m pip install . in the root with Python 3.10+ and a C++17 compiler."],
  js:["在网页中引入 web/pixels.js，同目录放置 pixels.wasm，通过 HTTP 打开。ctx 和 output 是两个画布的 2D 上下文，w 与 h 是输入宽高。","Load web/pixels.js and serve pixels.wasm alongside the page over HTTP. Use input and output 2D contexts named ctx and output, and the input dimensions w and h."],
  cli:["安装 Python 包后即可运行。加 --json grid.json 导出索引，加 --keep-background 保留原背景。","Install the Python package first. Add --json grid.json to save indices or --keep-background to retain the background."]
};
