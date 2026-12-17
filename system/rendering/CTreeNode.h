/** @file
 * @brief （概要）親への非所有参照と、子ノードの所有権を持つ汎用の木構造。
 */
#pragma once
#include <vector>
#include <memory>

template <typename T>
class CTreeNode 
{
public:
	T m_nodedata; ///< @brief （概要）このノードが保持する値。Tの所有規則に従う。
	CTreeNode<T>* m_parent{}; ///< @brief （概要）親への非所有参照。設定・整合性の維持は木を構築する呼び出し側が担当する。
	std::vector<std::unique_ptr<CTreeNode<T>>> m_children; ///< @brief （概要）子を所有する。親ノード破棄時に子の部分木も破棄する。

    /** @brief （概要）子の所有権をこのノードへ移す。親参照を自動で設定する処理は持たない。
     * @param child （引数）追加する子。呼び出し側は所有権を移動して渡す。 */
	void Addchild(std::unique_ptr<CTreeNode<T>> child) {
		
		m_children.push_back(std::move(child));
	}	
};