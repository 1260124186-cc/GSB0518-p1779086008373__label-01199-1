#pragma once
#include "naive_bayes.h"
#include "tokenizer.h"

void startServer(NaiveBayes& model, Tokenizer& tokenizer, int port);
