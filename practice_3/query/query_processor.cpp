#include "query_processor.h"

using namespace std;

bool QueryProcessor::matchesQuery(const JsonValue& document, const JsonValue& query) {
    return evaluateLogicalOp(document, query);
}

bool QueryProcessor::evaluateLogicalOp(const JsonValue& document, const JsonValue& query) {
    if (query.getType() != JsonValue::OBJECT) {
        return false;
    }

    const JsonObject* query_obj = query.getObject();
    
    if (query_obj->contains("$or")) {
        JsonValue or_conditions = query_obj->get("$or");
        if (or_conditions.getType() == JsonValue::ARRAY) {
            const JsonArray* conditions = or_conditions.getArray();
            for (size_t i = 0; i < conditions->size(); i++) {
                if (evaluateLogicalOp(document, conditions->get(i))) {
                    return true;
                }
            }
            return false;
        }
    }
    
    if (query_obj->contains("$and")) {
        JsonValue and_conditions = query_obj->get("$and");
        if (and_conditions.getType() == JsonValue::ARRAY) {
            const JsonArray* conditions = and_conditions.getArray();
            for (size_t i = 0; i < conditions->size(); i++) {
                if (!evaluateLogicalOp(document, conditions->get(i))) {
                    return false;
                }
            }
            return true;
        }
    }

    for (size_t i = 0; i < query_obj->size(); i++) {
        const string& field = query_obj->getKey(i);
        if (field != "$or" && field != "$and") {
            JsonValue condition = query_obj->getValue(i);
            if (!evaluateFieldCondition(document, field, condition)) {
                return false;
            }
        }
    }
    
    return true;
}

bool QueryProcessor::evaluateFieldCondition(const JsonValue& document, const string& field, const JsonValue& condition) {
    JsonValue doc_value = getFieldValue(document, field);
    
    if (condition.getType() == JsonValue::OBJECT) {
        const JsonObject* condition_obj = condition.getObject();
        for (size_t i = 0; i < condition_obj->size(); i++) {
            const string& op = condition_obj->getKey(i);
            JsonValue op_value = condition_obj->getValue(i);
            if (!evaluateOperator(doc_value, op, op_value)) {
                return false;
            }
        }
        return true;
    } else {
        return evaluateOperator(doc_value, "$eq", condition);
    }
}

bool QueryProcessor::evaluateOperator(const JsonValue& doc_value, const string& op, const JsonValue& query_value) {
    if (op == "$eq") {
        return doc_value == query_value;
    } else if (op == "$gt") {
        return doc_value > query_value;
    } else if (op == "$lt") {
        return doc_value < query_value;
    } else if (op == "$like") {
        if (doc_value.getType() == JsonValue::STRING && query_value.getType() == JsonValue::STRING) {
            return stringMatchesPattern(doc_value.getString(), query_value.getString());
        }
        return false;
    } else if (op == "$in") {
        if (query_value.getType() == JsonValue::ARRAY) {
            return valueInArray(doc_value, query_value);
        }
        return false;
    }
    
    return false;
}

JsonValue QueryProcessor::getFieldValue(const JsonValue& document, const string& field) {
    if (document.getType() != JsonValue::OBJECT) {
        return JsonValue();
    }
    
    const JsonObject* doc_obj = document.getObject();
    
    if (doc_obj->contains(field)) {
        return doc_obj->get(field);
    }
    
    return JsonValue();
}

bool QueryProcessor::stringMatchesPattern(const string& str, const string& pattern) {
    string wildcard_pattern;
    for (size_t i = 0; i < pattern.length(); i++) {
        if (pattern[i] == '%') {
            wildcard_pattern += '*';
        } else if (pattern[i] == '_') {
            wildcard_pattern += '?';
        } else {
            wildcard_pattern += pattern[i];
        }
    }
    
    const char* s = str.c_str();
    const char* p = wildcard_pattern.c_str();
    const char* star = nullptr;
    const char* ss = s;
    
    while (*s) {
        if (*p == '*') {
            star = p++;
            ss = s;
        } else if (*p == '?' || *p == *s) {
            p++;
            s++;
        } else if (star) {
            p = star + 1;
            s = ++ss;
        } else {
            return false;
        }
    }
    
    while (*p == '*') {
        p++;
    }
    
    return !*p;
}

bool QueryProcessor::valueInArray(const JsonValue& value, const JsonValue& array) {
    if (array.getType() != JsonValue::ARRAY) {
        return false;
    }
    
    const JsonArray* arr = array.getArray();
    for (size_t i = 0; i < arr->size(); i++) {
        if (value == arr->get(i)) {
            return true;
        }
    }
    
    return false;
}
