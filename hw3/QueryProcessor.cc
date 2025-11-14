/*
 * Copyright ©2025 Chris Thachuk & Naomi Alterman.  All rights reserved.
 * Permission is hereby granted to students registered for University of
 * Washington CSE 333 for use solely during Autumn Quarter 2025 for
 * purposes of the course.  No other use, copying, distribution, or
 * modification is permitted without prior written consent. Copyrights
 * for third-party components of this work must be honored.  Instructors
 * interested in reusing these course materials should contact the
 * author.
 */

#include "./QueryProcessor.h"

#include <iostream>
#include <algorithm>
#include <list>
#include <string>
#include <vector>
#include <map>

extern "C" {
  #include "./libhw1/CSE333.h"
}

using std::list;
using std::sort;
using std::string;
using std::vector;

namespace hw3 {

QueryProcessor::QueryProcessor(const list<string> &index_list, bool validate) {
  // Stash away a copy of the index list.
  index_list_ = index_list;
  array_len_ = index_list_.size();
  Verify333(array_len_ > 0);

  // Create the arrays of DocTableReader*'s. and IndexTableReader*'s.
  dtr_array_ = new DocTableReader*[array_len_];
  itr_array_ = new IndexTableReader*[array_len_];

  // Populate the arrays with heap-allocated DocTableReader and
  // IndexTableReader object instances.
  list<string>::const_iterator idx_iterator = index_list_.begin();
  for (int i = 0; i < array_len_; i++) {
    FileIndexReader fir(*idx_iterator, validate);
    dtr_array_[i] = fir.NewDocTableReader();
    itr_array_[i] = fir.NewIndexTableReader();
    idx_iterator++;
  }
}

QueryProcessor::~QueryProcessor() {
  // Delete the heap-allocated DocTableReader and IndexTableReader
  // object instances.
  Verify333(dtr_array_ != nullptr);
  Verify333(itr_array_ != nullptr);
  for (int i = 0; i < array_len_; i++) {
    delete dtr_array_[i];
    delete itr_array_[i];
  }

  // Delete the arrays of DocTableReader*'s and IndexTableReader*'s.
  delete[] dtr_array_;
  delete[] itr_array_;
  dtr_array_ = nullptr;
  itr_array_ = nullptr;
}

// This structure is used to store a index-file-specific query result.
typedef struct {
  DocID_t doc_id;  // The document ID within the index file.
  int rank;        // The rank of the result so far.
} IdxQueryResult;

// Helper function to process a single query word against a map of docID ranks.
// Returns false if the word is not found.
// Updates docid_ranks in place to contain only documents that have this word,
// with their ranks incremented by the number of occurrences.
static bool ProcessWord(const string &word,
                       IndexTableReader *itr,
                       std::map<DocID_t, int> *docid_ranks) {
  DocIDTableReader *ditr = itr->LookupWord(word);

  if (ditr == nullptr) {
    docid_ranks->clear();
    return false;
  }

  list<DocIDElementHeader> docid_list = ditr->GetDocIDList();
  delete ditr;

  if (docid_ranks->empty()) {
    for (const auto &doc_header : docid_list) {
      (*docid_ranks)[doc_header.doc_id] = doc_header.num_positions;
    }
  } else {
    std::map<DocID_t, int> new_ranks;
    for (const auto &doc_header : docid_list) {
      if (docid_ranks->find(doc_header.doc_id) != docid_ranks->end()) {
        new_ranks[doc_header.doc_id] =
            (*docid_ranks)[doc_header.doc_id] + doc_header.num_positions;
      }
    }
    *docid_ranks = new_ranks;
  }

  return !docid_ranks->empty();
}

// Helper function to process all query words against a single index file.
// Returns a map from docID to rank for documents matching all query words.
static std::map<DocID_t, int> ProcessIndex(const vector<string> &query,
                                           IndexTableReader *itr) {
  std::map<DocID_t, int> docid_ranks;
  for (const string &word : query) {
    if (!ProcessWord(word, itr, &docid_ranks)) {
      return std::map<DocID_t, int>();
    }
  }

  return docid_ranks;
}

// Helper function to convert docID->rank map to QueryResults with filenames.
static void AddResultsFromIndex(const std::map<DocID_t, int> &docid_ranks,
                                DocTableReader *dtr,
                                vector<QueryProcessor::QueryResult> *results) {
  for (const auto &pair : docid_ranks) {
    QueryProcessor::QueryResult result;
    string doc_name;
    if (dtr->LookupDocID(pair.first, &doc_name)) {
      result.document_name = doc_name;
      result.rank = pair.second;
      results->push_back(result);
    }
  }
}

vector<QueryProcessor::QueryResult>
QueryProcessor::ProcessQuery(const vector<string> &query) const {
  Verify333(query.size() > 0);

  // STEP 1.
  // (the only step in this file)
  vector<QueryProcessor::QueryResult> final_result;

  for (int idx = 0; idx < array_len_; idx++) {
    std::map<DocID_t, int> docid_ranks = ProcessIndex(query, itr_array_[idx]);
    AddResultsFromIndex(docid_ranks, dtr_array_[idx], &final_result);
  }

  // Sort the final results.
  sort(final_result.begin(), final_result.end());
  return final_result;
}

}  // namespace hw3
