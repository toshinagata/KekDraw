const pageName = "KekDrawヘルプ"
const chapters = [
    {
        title: "トップページ",
        file: "index.html",
        sections: [
            { title: "目次", id: "toc_title" }
        ]
    },
    {
        title: "はじめに",
        file: "getting_started.html",
        sections: [
            { title: "これは何？", id: "whatisthis" },
            { title: "対応プラットフォーム", id: "system" },
            { title: "インストール", id: "install" }
        ]
    },
    {
        title: "メイン画面",
        file: "main_screen.html",
        sections: [
            { title: "画面構成", id: "screen" },
            { title: "描画ツール", id: "drawing_tools" }
        ]
    },
    {
        title: "結合ツール",
        file: "bond_tools.html",
        sections: [
            { title: "通常結合ツール", id: "normal_bond_tool" },
            { title: "くさび形結合・ハッシュ型結合ツール", id: "wedged_bond_tool" },
            { title: "太線結合ツール・破線結合ツール", id: "bold_bond_tool" }
        ]
    },
    {
        title: "ユーティリティツール",
        file: "utility_tools.html",
        sections: [
            { title: "環ツール", id: "ring_tool" },
            { title: "ラベルツール", id: "label_tool" },
            { title: "修飾記号ツール", id: "modifier_tool" },
            { title: "キャプションツール", id: "caption_tool" }
        ]
    },
    {
        title: "図形ツール",
        file: "shape_tools.html",
        sections: [
            { title: "矢印ツール", id: "arrow_tool" },
            { title: "円弧ツール", id: "arc_tool" },
            { title: "長方形ツール・楕円ツール", id: "rect_tool" },
            { title: "曲線ツール", id: "curve_tool" }
        ]
    },
    {
        title: "編集ツール",
        file: "editing_tools.html",
        sections: [
            { title: "投げ縄ツール", id: "lasso_tool" },
            { title: "消しゴムツール", id: "eraser_tool" }
        ]
    },
    {
        title: "オブジェクトメニュー",
        file: "object_menu.html",
        sections: [
            { title: "画像の挿入", id: "insert_image" },
            { title: "画像のトリミング", id: "trim_image" },
            { title: "最前面に出す／最背面に送る", id: "front_back" }
        ]
    },
    {
        title: "プロパティパネル",
        file: "property_panel.html",
        sections: [
            { title: "文書設定", id: "document_settings" },
            { title: "線幅", id: "line_width" },
            { title: "線の色", id: "stroke_color" },
            { title: "塗りつぶしの色", id: "fill_color" }
        ]
    },
    {
        title: "印刷、保存、エクスポート、コピー",
        file: "save_export.html",
        sections: [
            { title: "印刷とページ設定", id: "print" },
            { title: "ファイルへの保存", id: "save" },
            { title: "ファイルへのエクスポート", id: "export" },
            { title: "クリップボードへのコピー", id: "copy" }
        ]
    },
    {
        title: "著作権とライセンス",
        file: "copyright.html",
        sections: [
            { title: "著作権", id: "copyright" },
            { title: "ライセンス", id: "license" },
            { title: "サードパーティライブラリ", id: "third-party" }
        ]
    }
];

document.addEventListener("DOMContentLoaded", () => {
    // 1. Identify the current HTML file (defaults to first chapter if opened at root)
    const currentFile = window.location.pathname.split("/").pop() || chapters[0].file;
    const currentIndex = chapters.findIndex(ch => ch.file === currentFile);

    // 2. Build 目次 (TOC)
    let tocHtml = '<ul class="toc-list">';
    chapters.forEach((ch, chIdx) => {
        const chNum = chIdx + 1;
        const isCurrent = (chIdx === currentIndex);
        const activeClass = isCurrent ? ' class="active"' : '';

        tocHtml += `<li${activeClass}><a href="${ch.file}">${chNum}. ${ch.title}</a>`;

        if (ch.sections && ch.sections.length > 0) {
            tocHtml += '<ul>';
            ch.sections.forEach((sec, secIdx) => {
                const secNum = `${chNum}-${secIdx + 1}`;
                tocHtml += `<li><a href="${ch.file}#${sec.id}">${secNum}. ${sec.title}</a></li>`;
            });
            tocHtml += '</ul>';
        }
        tocHtml += '</li>';
    });
    tocHtml += '</ul>';

    const tocElement = document.getElementById('toc');
    if (tocElement) {
        tocElement.innerHTML = tocHtml;
    }

    const topTocElement = document.getElementById('toc-toppage');
    if (topTocElement) {
        topTocElement.innerHTML = tocHtml;
    }

    // 3. Build Previous / Next Navigation Links (for both top and bottom)
    let naviHtml = '<div class="navi-links">';
    if (currentIndex > 0) {
        const prevCh = chapters[currentIndex - 1];
        naviHtml += `<a class="navi-prev" href="${prevCh.file}">&laquo; 前へ: ${currentIndex}. ${prevCh.title}</a> `;
    }
    if (currentIndex !== -1 && currentIndex < chapters.length - 1) {
        const nextCh = chapters[currentIndex + 1];
        naviHtml += `<a class="navi-next" href="${nextCh.file}">次へ: ${currentIndex + 2}. ${nextCh.title} &raquo;</a>`;
    }
    naviHtml += '</div>';

    // Populate all elements with class="navi"
    const naviElements = document.querySelectorAll('.navigation');
    naviElements.forEach(el => {
        el.innerHTML = naviHtml;
    });

    // 4. Dynamically Update Page Headings (h1 and h2) & Browser Title
    if (currentIndex !== -1) {
        const currentCh = chapters[currentIndex];
        const chNum = currentIndex + 1;

        // Update <h1>
        const h1 = document.querySelector('h1');
        if (h1 && !h1.classList.contains('nosubst') && h1.id !== 'nosubst') {
            h1.textContent = `${chNum}. ${currentCh.title}`;
        }

        // Update browser tab title
        document.title = `${pageName}: ${chNum}. ${currentCh.title}`;

        // Update <h2> tags matching section IDs
        currentCh.sections.forEach((sec, secIdx) => {
            const h2 = document.getElementById(sec.id);
            if (h2 && !h2.classList.contains('nosubst') && h2.id !== 'nosubst') {
                h2.textContent = `${chNum}-${secIdx + 1}. ${sec.title}`;
            }
        });
    }

    // 5. Insert "ページ先頭へ戻る" at the end of each subsection
    const mainContent = document.querySelector('#content');
    if (mainContent) {
        const subheadings = Array.from(mainContent.querySelectorAll('h2')).filter(h2 =>
            !h2.classList.contains('nosubst') && h2.id !== 'nosubst');
        const topLinkHtml = '<div class="back-to-top"><a href="#">&uarr; ページ先頭へ戻る</a></div>';

        // Insert before every <h2> except the first one
        subheadings.forEach((h2, index) => {
            if (index > 0) {
                h2.insertAdjacentHTML('beforebegin', topLinkHtml);
            }
        });

        // Also insert after the last subsection (right before the bottom navigation)
        if (subheadings.length > 0) {
            const naviBlocks = mainContent.querySelectorAll('.navigation');
            const bottomNavi = naviBlocks[naviBlocks.length - 1];
            if (bottomNavi) {
                bottomNavi.insertAdjacentHTML('beforebegin', topLinkHtml);
            }
        }
    }
});
