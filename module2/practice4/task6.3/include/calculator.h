#ifndef CALCULATOR_H
#define CALCULATOR_H

#include "parser.h"
#include "plugin_manager.h"

double evaluate(ASTNode *node, const PluginManager *plugins, PluginStatus *status);

#endif
