
#pragma once

#include "ui.h"
#include "items.hpp"
#include "UiState.h"
#include <list>
#include <numeric>
#include <algorithm>

template <typename OriginalEntryType>
class ListCount : public Number {

public:
    ListCount(TRef<UiList<OriginalEntryType>> list) :
        Number(list)
    {
    }

    TRef<UiList<OriginalEntryType>> GetSourceList() {
        return (TRef<UiList<OriginalEntryType>>)(UiList<OriginalEntryType>*)GetChild(0);
    }

    void Evaluate() override {
        const std::vector<OriginalEntryType>& list = GetSourceList()->GetList();
        GetValueInternal() = (float)(list.size());
    }
};

// Position of the first entry the callback accepts, or -1.
class ListFind : public Number {
    std::function<TRef<Boolean>(sol::object)> m_callback;

public:
    ListFind(const TRef<UiList<sol::object>>& list, std::function<TRef<Boolean>(sol::object)> callback) :
        m_callback(callback),
        Number(list)
    {
    }

    void Evaluate() override {
        const std::vector<sol::object>& list = ((UiList<sol::object>*)GetChild(0))->GetList();

        GetValueInternal() = -1.0f;
        for (size_t i = 0; i < list.size(); ++i) {
            if (m_callback(list[i])->GetValue()) {
                GetValueInternal() = (float)i;
                return;
            }
        }
    }
};

template <typename T>
std::vector<int> sortReturnIndices(const std::vector<T> &v) {
    std::vector<int> indices(v.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::sort(indices.begin(), indices.end(), [&v](int a, int b) {
        return v[a] < v[b];
    });

    return indices;
}

template <typename EntryType>
class SortedList : public UiList<EntryType> {

private:
    std::function<TRef<Number>(EntryType)> m_callback;

    std::vector<TRef<Number>> m_vNumbers;

public:
    SortedList(const TRef<UiList<EntryType>>& list, std::function<TRef<Number>(EntryType)> callback) :
        m_callback(callback),
        m_vNumbers({}),
        UiList({}, list)
    {
    }

    ~SortedList() {
        for (auto numberEntry : m_vNumbers) {
            numberEntry->RemoveParent(this);
        }
    }

    TRef<UiList<EntryType>> GetSourceList() {
        return (TRef<UiList<EntryType>>)(UiList<EntryType>*)GetChild(0);
    }

    void Evaluate() override {
        const std::vector<EntryType>& listSource = GetSourceList()->GetList();

        {
            //Can be improved: The following re-evaluation should only be done when the source list gets a Changed event
            for (auto numberEntry : m_vNumbers) {
                numberEntry->RemoveParent(this);
            }
            m_vNumbers.resize(0);
            for (auto sourceEntry : listSource) {
                TRef<Number> numberNewEntry = m_callback(sourceEntry);
                numberNewEntry->AddParent(this);
                m_vNumbers.push_back(numberNewEntry);
            }
        }

        //get the scores for each entry
        auto vFloats = std::vector<float>({});
        for (const TRef<Number>& value : m_vNumbers) {
            vFloats.push_back(value->GetValue());
        }

        //sort the scores
        std::vector<int> vSortedIndices = sortReturnIndices(vFloats);

        //get the result based on the sorted indices
        std::vector<EntryType> listResult({});
        for (int index : vSortedIndices) {
            listResult.push_back(listSource[index]);
        }

        GetListInternal() = listResult;
    }
};

class ListNamespace {
public:
    static void AddNamespace(LuaScriptContext& context) {
        sol::table table = context.GetLua().create_table();

        context.GetLua().new_usertype<ListEntrySink>("ListEntrySink",
            "new", sol::no_constructor
        );

        context.GetLua().new_usertype<TRef<UiList<sol::object>>>("UiList",
            "new", sol::no_constructor,
            "Get", [](const TRef<UiList<sol::object>>& list, std::string key) {
                if (key == "append entry") {
                    return ListEntrySink{ list, true };
                }
                if (key == "remove entry") {
                    return ListEntrySink{ list, false };
                }
                throw std::runtime_error("Expected 'append entry' or 'remove entry', got: " + key);
            }
        );

        table["CreateEventSink"] = [](sol::table entries) {
            std::vector<sol::object> list;
            for (size_t i = 1; i <= entries.size(); ++i) {
                list.push_back(entries.get<sol::object>(i));
            }
            return (TRef<UiList<sol::object>>)new UiList<sol::object>(list);
        };

        table["Find"] = [&context](TRef<UiList<sol::object>> list, sol::function callback) {
            auto wrapped_callback = context.WrapCallback<TRef<Boolean>, sol::object>(callback, new Boolean(false));

            return (TRef<Number>)new ListFind(list, wrapped_callback);
        };

        table["Map"] = [&context](TRef<UiList<sol::object>> list, sol::function callback) {
            auto wrapped_callback = context.WrapCallback<sol::object, sol::object, TRef<Number>>(callback, sol::nil);

            return (TRef<UiList<sol::object>>)new MappedList<sol::object, sol::object>(list, wrapped_callback);
        };
        table["MapToImages"] = table["Map"];

        table["Sort"] = [&context](TRef<UiList<sol::object>> list, sol::function callback) {
            auto wrapped_callback = context.WrapCallback<TRef<Number>, sol::object>(callback, new Number(0.0f));

            return (TRef<UiList<sol::object>>)new SortedList<sol::object>(list, wrapped_callback);
        };

        table["Count"] = [](TRef<UiList<sol::object>> list) {
            return (TRef<Number>)new ListCount<sol::object>(list);
        };

        context.GetLua().set("List", table);
    }
};
