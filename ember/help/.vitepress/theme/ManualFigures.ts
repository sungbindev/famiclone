/*
 * ------------------------------------------------------------------------
 * 名称：ManualFigures.ts
 * 说明：使用手册页面的图文并排：页面挂载后把每一张截图与它前面的说明（段落、列表或表格）包进一个左右两栏的容器，
 *       文字在左、图在右，图小一些，不用上下堆叠占满整栏；窄窗口时退回上下排列。只处理 help/manual/ 的页面。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-29
 * 备注：截图在 Markdown 里是独立一段的图片，渲染后是 .vp-doc 下包着 img 的 p；把它和上一个兄弟节点一起移进容器，
 *       不改变文字内容。SPA 切换页面时正文会重绘，用 MutationObserver 重新处理；已处理的图不再重复包。
 * ------------------------------------------------------------------------
 */

import { onMounted, onUnmounted } from 'vue';
import { useRoute } from 'vitepress';

/** 把一张截图与它前面的说明包成图文并排的一节。 */
function wrapFigure(img: HTMLImageElement) {
  const pic = img.closest('p');
  const container = pic?.parentElement;
  if (!pic || !container || pic.dataset.figureDone) return;
  const text = pic.previousElementSibling;
  // 前面没有可并排的说明（如开头紧跟标题的图）时保持原样
  if (!text || /^H[1-6]$/.test(text.tagName)) return;
  pic.dataset.figureDone = '1';
  const doc = container.ownerDocument;
  const figure = doc.createElement('div');
  figure.className = 'manual-figure';
  const textCol = doc.createElement('div');
  textCol.className = 'manual-figure__text';
  const picCol = doc.createElement('div');
  picCol.className = 'manual-figure__pic';
  container.insertBefore(figure, text);
  textCol.appendChild(text);
  picCol.appendChild(pic);
  figure.appendChild(textCol);
  figure.appendChild(picCol);
}

/** 处理当前页里的全部截图。 */
function processPage() {
  for (const img of document.querySelectorAll<HTMLImageElement>('.vp-doc img')) wrapFigure(img);
}

/** 注册使用手册的图文并排（在默认主题的 Layout 里调用）。 */
export function useManualFigures() {
  const route = useRoute();
  let observer: MutationObserver | null = null;
  let scheduled = 0;

  const schedule = () => {
    if (!route.path.startsWith('/manual/')) return;
    cancelAnimationFrame(scheduled);
    scheduled = requestAnimationFrame(processPage);
  };

  onMounted(() => {
    schedule();
    // 观察正文容器：SPA 切换页面时容器可能被整个替换，所以观察它的上层，正文重绘后重新处理
    observer = new MutationObserver(schedule);
    const root = document.querySelector('#VPContent') ?? document.body;
    observer.observe(root, { childList: true, subtree: true });
  });

  onUnmounted(() => {
    observer?.disconnect();
    cancelAnimationFrame(scheduled);
  });
}