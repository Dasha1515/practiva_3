#ifndef QUERY_PROCESSOR_H
#define QUERY_PROCESSOR_H

#include "json_parser.h"

using namespace std;

class QueryProcessor {
public:
    static bool matchesQuery(const JsonValue& document, const JsonValue& query);
    
private:
    static bool evaluateLogicalOp(const JsonValue& document, const JsonValue& query);
    static bool evaluateFieldCondition(const JsonValue& document, const string& field, const JsonValue& condition);
    static bool evaluateOperator(const JsonValue& doc_value, const string& op, const JsonValue& query_value);
    static JsonValue getFieldValue(const JsonValue& document, const string& field);
    static bool stringMatchesPattern(const string& str, const string& pattern);
    static bool valueInArray(const JsonValue& value, const JsonValue& array);
};

#endif
