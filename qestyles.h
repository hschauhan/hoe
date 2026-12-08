    /* root style, must be complete - Gruvbox Dark */
    STYLE_DEF(QE_STYLE_DEFAULT, "default",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x28, 0x28, 0x28),
              QE_FAMILY_FIXED, 12)

    /* system styles */
    STYLE_DEF(QE_STYLE_MODE_LINE, "mode-line",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x3c, 0x38, 0x36),
              0, 0)
    STYLE_DEF(QE_STYLE_MINIBUF, "minibuf",
              QERGB(0xfa, 0xbd, 0x2f), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_STATUS, "status",
              QERGB(0xfa, 0xbd, 0x2f), COLOR_TRANSPARENT,
              0, 0)

    /* default style for HTML/CSS2 pages */
    STYLE_DEF(QE_STYLE_CSS_DEFAULT, "css-default",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x28, 0x28, 0x28),
              QE_FAMILY_SERIF, 12)

    /* coloring styles */
    STYLE_DEF(QE_STYLE_MARGIN_HIGHLIGHT, "margin-highlight",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x3c, 0x38, 0x36),
              0, 0)
    STYLE_DEF(QE_STYLE_HIGHLIGHT, "highlight",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x50, 0x49, 0x45),
              0, 0)
    STYLE_DEF(QE_STYLE_SELECTION, "selection",
              QERGB(0xeb, 0xdb, 0xb2), QERGB(0x50, 0x49, 0x45),
              0, 0)
    /* Mehendi green for comments */
    STYLE_DEF(QE_STYLE_COMMENT, "comment",
              QERGB(0x8a, 0x9a, 0x5b), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PREPROCESS, "preprocess",
              QERGB(0xfe, 0x80, 0x19), COLOR_TRANSPARENT,
              0, 0)
    /* Very light red for strings */
    STYLE_DEF(QE_STYLE_STRING, "string",
              QERGB(0xf0, 0x71, 0x67), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_KEYWORD, "keyword",
              QERGB(0xfb, 0x49, 0x34), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_FUNCTION, "function",
              QERGB(0xfa, 0xbd, 0x2f), COLOR_TRANSPARENT,
              0, 0)
    /* White / light foreground for variable names */
    STYLE_DEF(QE_STYLE_VARIABLE, "variable",
              QERGB(0xeb, 0xdb, 0xb2), COLOR_TRANSPARENT,
              0, 0)
    /* Light blue for types and inline */
    STYLE_DEF(QE_STYLE_TYPE, "type",
              QERGB(0x83, 0xa5, 0x98), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_TAG, "tag",
              QERGB(0x8e, 0xc0, 0x7c), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_CSS, "css",
              QERGB(0x8e, 0xc0, 0x7c), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PATCH_HUNK, "patch-hunk",
              QERGB(0x83, 0xa5, 0x98), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PATCH_INDEX, "patch-index",
              QERGB(0xfe, 0x80, 0x19), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PATCH_FILE_META, "patch-file-meta",
              QERGB(0xfa, 0xbd, 0x2f), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PATCH_ADDITION, "patch-addition",
              QERGB(0xb8, 0xbb, 0x26), COLOR_TRANSPARENT,
              0, 0)
    STYLE_DEF(QE_STYLE_PATCH_DELETION, "patch-deletion",
              QERGB(0xfb, 0x49, 0x34), COLOR_TRANSPARENT,
              0, 0)
