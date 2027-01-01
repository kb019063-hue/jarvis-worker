# Accessor fields did not parse

**Accessor fields did not parse**

## Files

src/js/JsParser.cpp

## Described in

[phase 1603](docs/phases/1603-accessor-fields-desugar-in-the-parser.md), [finding 1603](docs/findings/1603-desugaring-in-the-parser-serves-both-evaluators.md)

## Note

2 test262 grammar-field-accessor tests gained (15,667 → 15,669); `accessor name` desugars in the parser to a minted private backing field plus a synthesized get/set pair, so both evaluators see ordinary members
