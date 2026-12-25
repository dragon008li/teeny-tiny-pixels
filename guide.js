"use strict";

const snippets = {
  install: "python -m pip install .",
  python: [
    "from PIL import Image",
    "from teeny_tiny_pixels import pixelate",
    "",
    "with Image.open('examples/source.png') as image:",
    "    grid = pixelate(image, size=48, colors='auto', lines=True)",
    "",
    "grid.to_image(scale=12).save('car.png')",
    "print(grid.palette, grid.indices.shape)"
  ].join("\n"),
  cli: "teeny-tiny-pixels examples/source.png car.png --size 48 --colors auto --lines --scale 12 --json car.json",
  web: [
    "const engine = await TeenyTinyPixels.create('pixels.wasm');",
    "const { data, width, height } = imageData;",
    "const grid = engine.pixelate(data, width, height, {",
    "  size: 48, colors: 'auto', lines: true",
    "});",
    "const output = new ImageData(grid.rgba, grid.width, grid.height);",
    "canvas.width = grid.width;",
    "canvas.height = grid.height;",
    "canvas.getContext('2d').putImageData(output, 0, 0);"
  ].join("\n"),
  palette:'["#182B42", "#465A78", "#8AB9C0", "#D78B8B", "#FF5438", "#FFF2B3"]'
};

function fillGuide() {
  const menu=element("aside"), doc=element("article","panel");
  function section(key) {
    const h=element("h2","",t(key));
    doc.append(h);
    menu.append(button(t(key),"",()=>h.scrollIntoView({block:"start"})));
  }
  function p(zh,en) {doc.append(element("p","",say(zh,en)));}
  function snippet(name,code) {
    const holder=element("div","code");
    const head=element("div","code-head");
    const copy=button(t("copy"),"quiet",()=>copyText(code,t("clipboard")));
    copy.innerHTML='<i data-icon="copy">'+svg("copy")+'</i>'+t("copy");
    head.append(element("strong","",name),copy);
    const pre=element("pre");
    pre.append(element("code","",code));
    holder.append(head,pre);
    doc.append(holder);
  }
  section("starter");
  p("选择一张示例，或拖入、粘贴自己的图片。左右拖动白色分隔线查看原图和像素图，双击可把分隔线移回中间。关闭对比可以只看结果。","Choose a sample, drop a file or paste an image. Drag the white divider to compare it with the original. Double-click to center it, or turn Compare off to see just the result.");
  p("先试试把长边缩到 48 格，看看主体的轮廓和小亮点还在不在。遇到容易断开的电线、栏杆和轮廓线，再打开细线保护。工坊会从图片中自动选色。","Try 48 pixels on the long side and look for recognizable contours and small highlights. If wires, railings or outlines break up, try Thin lines. The studio picks colors from the image automatically.");
  section("controls");
  p("分辨率预设按最长边等比缩小。最后一个按钮可指定宽高，范围各为 1 到 256。指定的比例与原图不同时会拉伸，不会自动裁切。","Presets preserve aspect ratio and set the long side. The last button sets an exact width and height between 1 and 256. A different ratio stretches the image without cropping.");
  p("默认根据可见格数和画面的颜色分布估算用色，最多 64 色。「自动」旁显示实际用色。色数较少时，柔和渐变可能分成色块。想控制上限，可以展开「颜色」输入 1 到 256 之间的整数，或点「不限」。点击结果色块可复制色值。","Auto estimates a palette of up to 64 colors from the visible cells and their colors. The number beside Auto shows actual use. Smooth gradients can form bands with fewer colors. Expand Color to set a limit from 1 to 256 or choose No limit. Click a swatch to copy its color.");
  p("可以导入 JSON 颜色列表或已导出的网格 JSON，最多支持 1,024 个不同的颜色。切换图片时会保留你导入的色板。点「恢复自动选色」回到默认设置。从效果对照带回来的固定色板只用于当前图片。","Import a JSON list or an exported grid JSON with up to 1,024 distinct colors. Your imported palette stays active when you change images. Choose Restore auto to return to the default. A fixed palette from Compare applies only to its original image.");
  snippet("palette.json",snippets.palette);
  p("PNG 默认按实际格数输出，按钮右侧可以选择放大倍率。导出不会包含预览网格、分隔线或原图。JSON 始终保留原始宽高，indices[y][x] 从 0 开始索引 palette，-1 代表透明空格。","PNG uses native dimensions by default. Choose a scale on the right of the button. Downloads omit the grid overlay, divider and source image. JSON always keeps native dimensions. The value at indices[y][x] indexes palette from zero. A value of -1 marks an empty pixel.");
  section("limits");
  p("细节增强优先考虑局部反差。细线保护会额外强调连续线条，也可能放大草丛和毛发里的纹理。小特征仍会在极低分辨率下合并。","Detail emphasizes local contrast. Thin lines gives continuous strokes extra weight and can also amplify fur or foliage. At very low resolutions small features may merge.");
  p("工具处理静态图。请优先使用 sRGB 的 PNG、JPEG 或 WebP。透明度按覆盖率转换为显示或空格，不保留半透明。浏览器的解码和色彩管理可能使结果略有差别。","Use still sRGB PNG, JPEG or WebP images for best results. Alpha coverage becomes visible or empty, without partial transparency. Decoders and color management can affect the result.");
  section("build");
  p("Python 3.10 以上版本可以安装对应平台的 wheel。从源码安装需要 C++17 编译器。解压源码包后进入它的根目录，在独立 Python 环境中运行以下命令。","Install a compatible wheel with Python 3.10 or newer. Building from source also requires a C++17 compiler. Extract the core source and run these commands in a fresh Python environment from its root.");
  const link=element("a","",t("downloadSource")+" · ZIP");
  link.href=uri("core.zip");
  link.download="teeny-tiny-pixels-0.3.0-core.zip";
  doc.append(link);
  snippet(say("从源码安装","From source"),snippets.install);
  snippet("Python",snippets.python);
  snippet("CLI",snippets.cli);
  p("网页和 Python 接口共用 C++ 核心。示例显式启用 auto。直接使用库时，省略颜色数量和色板可保留不限色结果。浏览器示例假设已加载 pixels.js，并持有一份 ImageData 和一个输出 canvas。请通过 HTTP 或 HTTPS 加载 pixels.wasm。","The browser and Python wrappers share one C++ core. These examples request auto explicitly. Omit both the color limit and the palette in the library to keep unrestricted RGB. The browser example assumes pixels.js is loaded and you have an ImageData object and an output canvas. Serve pixels.wasm over HTTP or HTTPS.");
  snippet("JavaScript",snippets.web);
  section("privacyTitle");
  p("图片和设置只在此标签页处理。网站不上传照片、记录使用行为或发送转换结果。仅语言偏好保存在浏览器里。点击外部资料链接会访问相应网站。","Images and controls are processed in this tab. The app sends no images, usage logs or results to a server. Only the language preference is stored locally. External reference links open their respective websites.");
  doc.append(button(t("credits"),"text-link",()=>$("about").showModal()));
  $("manual").replaceChildren(menu,doc);
  const license=$("licenses");
  license.replaceChildren();
  function credit(zh,en) {license.append(element("p","",say(zh,en)));}
  credit("小熊猫、雪山晨光、迎风飞行、午后电车和星光药水使用 OpenAI 图像生成工具为项目制作，均为生成素材。缆车由示例脚本绘制。所有像素结果由 Teeny Tiny Pixels 计算。","Red panda, Alpine dawn, Into the wind, Sunlit tram and Starlight elixir were generated for this project with OpenAI image generation. The example script draws the cable car. Teeny Tiny Pixels computes every pixel result.");
  credit("两张实拍照片来自 scikit-image。Chelsea 由 Stefan van der Walt 拍摄，Coffee 由 Rachel Michetti 拍摄，Pikolo Espresso Bar 提供。两位摄影者均标注 CC0。","Two photographs come from scikit-image. Chelsea is by Stefan van der Walt. Coffee is by Rachel Michetti, courtesy of Pikolo Espresso Bar. Both photographers designate these images CC0.");
  const ref=element("a","",say("查看摄影者和 CC0 声明","Photography and CC0 notices"));
  ref.href="https://github.com/scikit-image/scikit-image/blob/v0.24.0/skimage/data/_fetchers.py";
  ref.target="_blank";ref.rel="noopener noreferrer";
  license.append(ref);
  credit("Teeny Tiny Pixels 采用 MIT 许可证。Pixelify Sans 与 DM Sans 两套字体均采用 SIL OFL 1.1。","Teeny Tiny Pixels uses the MIT license. Pixelify Sans and DM Sans are distributed under SIL OFL 1.1.");
  for (const [label,path] of [["MIT","LICENSE.txt"],["WebAssembly","THIRD_PARTY.txt"],["Pixelify Sans","fonts/pixelify-sans-LICENSE.txt"],["DM Sans","fonts/dm-sans-LICENSE.txt"]]) {
    const a=element("a","",label);
    a.download=path.split("/").pop();
    a.href=uri(path);
    license.append(a,document.createTextNode("  ·  "));
  }
  license.lastChild.remove();
}
