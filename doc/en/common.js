const pageName = "KekDraw Help"
const chapters = [
    {
        title: "Table of Contents",
        file: "index.html",
        sections: [
        ]
    },
    {
        title: "Getting Started",
        file: "getting_started.html",
        sections: [
            { title: "What is this?", id: "whatisthis" },
            { title: "Supported Platforms", id: "system" },
            { title: "Installation", id: "install" }
        ]
    },
    {
        title: "Main Screen",
        file: "main_screen.html",
        sections: [
            { title: "Screen Layout", id: "screen" },
            { title: "Drawing Tools", id: "drawing_tools" }
        ]
    },
    {
        title: "Bond Tools",
        file: "bond_tools.html",
        sections: [
            { title: "Normal Bond Tool", id: "normal_bond_tool" },
            { title: "Wedged and Hashed Bond Tool", id: "wedged_bond_tool" },
            { title: "Bold and Dashed Bond Tool", id: "bold_bond_tool" }
        ]
    },
    {
        title: "Utility Tools",
        file: "utility_tools.html",
        sections: [
            { title: "Ring Tool", id: "ring_tool" },
            { title: "Label Tool", id: "label_tool" },
            { title: "Modifier Tool", id: "modifier_tool" },
            { title: "Caption Tool", id: "caption_tool" }
        ]
    },
    {
        title: "Shape Tools",
        file: "shape_tools.html",
        sections: [
            { title: "Arrow Tool", id: "arrow_tool" },
            { title: "Arc Tool", id: "arc_tool" },
            { title: "Rectangle and Ellipse Tool", id: "rect_tool" },
            { title: "Curve Tool", id: "curve_tool" }
        ]
    },
    {
        title: "Editing Tools",
        file: "editing_tools.html",
        sections: [
            { title: "Lasso Tool", id: "lasso_tool" },
            { title: "Eraser Tool", id: "eraser_tool" }
        ]
    },
    {
        title: "Object Menu Commands",
        file: "object_menu.html",
        sections: [
            { title: "Insert Image", id: "insert_image" },
            { title: "Trim Image", id: "trim_image" },
            { title: "Bring to Front/Send to Back", id: "front_back" }
        ]
    },
    {
        title: "Property Panel",
        file: "property_panel.html",
        sections: [
            { title: "Document Settings", id: "document_settings" },
            { title: "Line Width", id: "line_width" },
            { title: "Stroke Color", id: "stroke_color" },
            { title: "Fill Color", id: "fill_color" }
        ]
    },
    {
        title: "Print, Save, Export and Copy",
        file: "save_export.html",
        sections: [
            { title: "Print and Page Setup", id: "print" },
            { title: "Save to File", id: "save" },
            { title: "Export to File", id: "export" },
            { title: "Copy to Clipboard", id: "copy" }
        ]
    },
    {
        title: "Copyright and License",
        file: "copyright.html",
        sections: [
            { title: "Copyright", id: "copyright" },
            { title: "License", id: "license" },
            { title: "Third-Party Libraries", id: "third-party" }
        ]
    }
];

document.addEventListener("DOMContentLoaded", () => {
    // 1. Identify the current HTML file (defaults to first chapter if opened at root)
    const currentFile = window.location.pathname.split("/").pop() || chapters[0].file;
    const currentIndex = chapters.findIndex(ch => ch.file === currentFile);

    // 2. Build Table of Contents (TOC)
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
        naviHtml += `<a class="navi-prev" href="${prevCh.file}">&laquo; Prev: ${currentIndex}. ${prevCh.title}</a> `;
    }
    if (currentIndex !== -1 && currentIndex < chapters.length - 1) {
        const nextCh = chapters[currentIndex + 1];
        naviHtml += `<a class="navi-next" href="${nextCh.file}">Next: ${currentIndex + 2}. ${nextCh.title} &raquo;</a>`;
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

    // 5. Insert "Return to Page Top" at the end of each subsection
    const mainContent = document.querySelector('#content');
    if (mainContent) {
        const subheadings = Array.from(mainContent.querySelectorAll('h2')).filter(h2 =>
            !h2.classList.contains('nosubst') && h2.id !== 'nosubst');
        const topLinkHtml = '<div class="back-to-top"><a href="#">&uarr; Return to Page Top</a></div>';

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
