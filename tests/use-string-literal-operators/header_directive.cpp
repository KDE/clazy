#include "header_directive.h"

#include "insertion.h" // Has no directive itself, so it gets no fix-it, even though the one above is visible

QString s = QStringLiteral("x"); // Warn, with fix-it, and without adding another directive
