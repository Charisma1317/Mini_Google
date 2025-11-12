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

vector<QueryProcessor::QueryResult>
QueryProcessor::ProcessQuery(const vector<string> &query) const {
  Verify333(query.size() > 0);

  // STEP 1.
  // (the only step in this file)
  vector<QueryProcessor::QueryResult> final_result;

  // Process each index file
  for (int idx = 0; idx < array_len_; idx++) {
    // Map from docID to rank for this index
    std::map<DocID_t, int> docid_ranks;
    
    // Process each query word
    for (const string &word : query) {
      // Look up the word in this index
      DocIDTableReader *ditr = itr_array_[idx]->LookupWord(word);
      
      if (ditr == nullptr) {
        // Word not found - no documents in this index match
        docid_ranks.clear();
        break;
      }
      
      // Get all docIDs for this word
      list<DocIDElementHeader> docid_list = ditr->GetDocIDList();
      delete ditr;
      
      if (docid_ranks.empty()) {
        // First word - initialize ranks
        for (const auto &doc_header : docid_list) {
          docid_ranks[doc_header.doc_id] = doc_header.num_positions;
        }
      } else {
        // Not the first word - filter and update ranks
        std::map<DocID_t, int> new_ranks;
        for (const auto &doc_header : docid_list) {
          if (docid_ranks.find(doc_header.doc_id) != docid_ranks.end()) {
            new_ranks[doc_header.doc_id] = 
                docid_ranks[doc_header.doc_id] + doc_header.num_positions;
          }
        }
        docid_ranks = new_ranks;
      }
      
      // If no documents remain, we're done with this index
      if (docid_ranks.empty()) {
        break;
      }
    }
    
    // Convert docid_ranks to QueryResults
    for (const auto &pair : docid_ranks) {
      QueryResult result;
      string doc_name;
      if (dtr_array_[idx]->LookupDocID(pair.first, &doc_name)) {
        result.document_name = doc_name;
        result.rank = pair.second;
        final_result.push_back(result);
      }
    }
  }


  // Sort the final results.
  sort(final_result.begin(), final_result.end());
  return final_result;
}

}  // namespace hw3
