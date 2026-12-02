/*
 * ------------------------------------------------------------------------
 * 名称：HomePage.ts
 * 说明：帮助文档站点的首页：以学习机为主角的欢迎区（真实窗口截图）、学习机三步快速开始（配真实界面截图）、
 *       红白机一行提示与四本手册的入口卡片；样式在 home.css，颜色只引用组件库令牌。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-29
 * 备注：截图与使用手册共用 help/manual/img/ 下的同一批文件；链接按站点规则用 .html 结尾（外壳的本机只读服务按文件路径提供页面）。
 * ------------------------------------------------------------------------
 */

import { h } from 'vue';
import heroShot from '../../manual/img/hero-sb2000.webp';
import romDialogShot from '../../manual/img/dlg-roms.webp';
import bootStackShot from '../../manual/img/step2-stack.webp';
import devicesShot from '../../manual/img/panel-devices.webp';

/** 用户可见的文字。 */
const TEXT = {
  eyebrow: 'EMBER · 学习机开发模拟器',
  titleA: '把学习机',
  titleB: '装进电脑',
  lead: '小霸王、步步高、裕兴、邦谷、金字塔、中华学习机——一键下载 ROM 就能开机。软盘、磁带、键盘、鼠标、打印机都齐备；红白机卡带拖进窗口即玩。',
  machines: ['小霸王 97', '小霸王 2000', '步步高', '裕兴', '邦谷', '金字塔', '中华学习机', '经典 FC'],
  manual: '使用手册',
  quick: '三步快速开始 ↓',
  hint: '想开发程序或写插件？下面四本手册按用途分开，各取所需。',
  heroAlt: 'Ember 主窗口：小霸王 2000 进入 SB-DOS 提示符',
  heroCaption: '小霸王 2000 进入 SB-DOS · 真实窗口截图',
  quickTitle: '学习机，三步开玩',
  quickMore: '完整步骤见使用手册 · 快速开始 →',
  nesTitle: '玩红白机？',
  nesMore: '卡带与键位详见使用手册 →',
  guidesTitle: '四本手册，按用途选',
  enter: '进入手册 →',
  github: 'GitHub 仓库'
} as const;

/** 首屏欢迎区：标语、机型标签、两个入口按钮与真实窗口截图。 */
function hero() {
  return h('section', { class: 'help-home__hero' }, [
    h('div', null, [
      h('div', { class: 'help-home__eyebrow' }, TEXT.eyebrow),
      h('h1', null, [TEXT.titleA, h('em', null, TEXT.titleB)]),
      h('p', { class: 'help-home__lead' }, TEXT.lead),
      h('div', { class: 'help-home__chips' }, TEXT.machines.map((name) => h('span', null, name))),
      h('div', { class: 'help-home__cta' }, [
        h('a', { class: 'help-home__btn help-home__btn--primary', href: '/manual/index.html' }, TEXT.manual),
        h('a', { class: 'help-home__btn help-home__btn--ghost', href: '#quick' }, TEXT.quick)
      ]),
      h('div', { class: 'help-home__hint' }, TEXT.hint)
    ]),
    h('figure', null, [
      h('div', { class: 'help-home__frame' }, [h('img', { src: heroShot, alt: TEXT.heroAlt })]),
      h('figcaption', null, TEXT.heroCaption)
    ])
  ]);
}

/** 一张快速开始卡片：序号、标题、说明，以及可选的键位行与截图。 */
function step(no: number, title: string, body: unknown[], extras: unknown[]) {
  return h('article', { class: 'help-home__step' }, [
    h('span', { class: 'help-home__no' }, String(no)),
    h('h3', null, title),
    h('p', null, body),
    ...extras
  ]);
}

/** 键位行：一组“按键 + 说明”。 */
function keys(items: [string, string][]) {
  return h(
    'div',
    { class: 'help-home__keys' },
    items.map(([key, label]) => h('span', null, [h('kbd', null, key), ` ${label}`]))
  );
}

/** 学习机三步快速开始与红白机一行提示。 */
function quickStart() {
  const path = (text: string) => h('span', { class: 'help-home__path' }, text);
  return h('section', { id: 'quick' }, [
    h('div', { class: 'help-home__sec-head' }, [
      h('h2', null, TEXT.quickTitle),
      h('a', { class: 'help-home__more', href: '/manual/start.html' }, TEXT.quickMore)
    ]),
    h('div', { class: 'help-home__steps' }, [
      step(1, '备齐 ROM', [path('设置 → 机型与 ROM'), '，点“下载 ROM”一键下载全部机型的 ROM 并自动添加；也可以自己准备 ', path('.rom'), ' 文件逐个添加。'], [
        h('div', { class: 'help-home__shot' }, [h('img', { src: romDialogShot, alt: '机型与 ROM 对话框：下载 ROM 按钮与各机型的 ROM 状态' })])
      ]),
      step(2, '选机型开机', [path('机器 → 选择机型'), '，点哪个就用它的 ROM 直接开机，并记住这个机型；之后点系统栏的运行按钮展开面板，点蓝色的“开机”（或 ', h('kbd', null, 'Ctrl+F9'), '）。'], [
        keys([['Ctrl+F8', '暂停 / 继续'], ['Ctrl+F7', '软复位'], ['Ctrl+F9', '开机 / 断电'], ['Ctrl+F11', '全屏']]),
        h('div', { class: 'help-home__shot' }, [h('img', { src: bootStackShot, alt: '上：机器菜单的选择机型子菜单；下：运行面板里蓝色的开机按钮' })])
      ]),
      step(3, '用盘带与外设', ['软盘、磁带镜像拖进窗口即载入；展开系统栏的设备按钮管理软驱。机器自带键盘直接用，裕兴等机型的鼠标也已接好。'], [
        h('div', { class: 'help-home__keys' }, [h('span', null, '点击画面后键盘交给机器'), h('span', null, '带 Ctrl、Alt 的快捷键仍由 Ember 处理')]),
        h('div', { class: 'help-home__shot' }, [h('img', { src: devicesShot, alt: '设备面板：软驱 A 已载入镜像，磁带机与打印机一行' })])
      ])
    ]),
    h('div', { class: 'help-home__nes' }, [
      h('strong', null, TEXT.nesTitle),
      h('span', null, ['文件 → 打开卡带（', h('kbd', null, 'Ctrl'), '+', h('kbd', null, 'O'), '），或把 .nes 拖进窗口；方向键 + ', h('kbd', null, 'Z'), ' ', h('kbd', null, 'X'), ' 开局。']),
      h('a', { href: '/manual/media.html' }, TEXT.nesMore)
    ])
  ]);
}

/** 一本手册的入口卡片。 */
function guide(tag: string, title: string, detail: string, href: string, primary = false) {
  return h('a', { class: primary ? 'help-home__guide help-home__guide--primary' : 'help-home__guide', href }, [
    h('span', { class: 'help-home__tag' }, tag),
    h('h3', null, title),
    h('p', null, detail),
    h('span', { class: 'help-home__go' }, TEXT.enter)
  ]);
}

/** 四本手册的入口卡片。 */
function guides() {
  return h('section', null, [
    h('div', { class: 'help-home__sec-head' }, [h('h2', null, TEXT.guidesTitle)]),
    h('div', { class: 'help-home__guides' }, [
      guide('玩游戏 · 日常使用', '使用手册', '学习机 ROM 与开机、软盘磁带、键盘手柄鼠标、画面声音、mapper 插件与常见问题。', '/manual/index.html', true),
      guide('为卡带写 mapper', '插件开发手册', '编写 mapper 插件，用调试服务验证存储区映射、寄存器、状态与脚本行为，快速测试排错。', '/plugin/index.html'),
      guide('自动化 · 脚本调试', '调试接口手册', 'WebSocket JSON-RPC 控制运行、读写内存、断点与监视、指令轨迹与截图，配合 FC Dev 或 Copilot 工具。', '/debug/index.html'),
      guide('C / 汇编开发', 'FC Dev 开发手册', '用 C 或汇编开发 NES 与 SB2000 程序：构建、打包、运行、调试，含系统调用、硬件行为与示例源码。', '/fcdev/index.html')
    ])
  ]);
}

/** 帮助文档站点的首页。 */
export function HomePage() {
  return h('div', { class: 'help-home' }, [
    hero(),
    quickStart(),
    guides(),
    h('footer', { class: 'help-home__footer' }, [
      h('span', null, TEXT.eyebrow),
      h('a', { href: 'https://github.com/sungbindev/famiclone', target: '_blank', rel: 'noreferrer' }, TEXT.github)
    ])
  ]);
}