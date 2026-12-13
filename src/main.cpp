#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

#include <alphalaneous.editortab_api/API.hpp>

#include <list>
#include <set>
#include <string>
#include <sstream>

using namespace geode::prelude;

// colors: 1-green, 2-blue, 3-pink, 4-gray, 5-darker gray, 6-red
// objects that should have darker button background
const std::set<short> DARKER_BUTTONS = {
    146, 147, 204, 206, 673, 674, 1340, 1340, 1341, 1342, 1343, 1344, 1345,
    144, 145, 205, 459, 
    498, 499, 500, 501, 277, 278, 719, 721, 990, 992, 1120, 1122, 1123, 1124, 1125, 1126, 1127, 1132, 1133,
    1134, 1135, 1136, 1137, 1138, 1139, 1241, 1242, 1243, 1244, 1245, 1246,
    1292, 1010, 1009, 1271, 1272, 1760, 1761, 1887, 1011, 1012, 1013, 1269, 1270, 1293, 1762, 1763, 1888,
    740, 741, 742
};

struct SelInfo : CCObject {
	SEL_MenuHandler m_defaultSelector;
	SelInfo(SEL_MenuHandler defaultSelector) : m_defaultSelector(defaultSelector) {
		this->autorelease();
	}
};


class $modify(MyEditorUI, EditorUI) {
	struct Fields {
		// settings
		short m_totalButtons = 20;
		
		// editor things
		bool m_reloadRequired = false;
		bool m_isFreezeMode = false;
		
		Ref<EditButtonBar> m_myBar;
		Ref<CreateMenuItem> m_activeBtn;
		Ref<CreateMenuItem> m_deleteBtn;
		Ref<CreateMenuItem> m_freezeBtn;
		
		// set and list with recent objects
		std::list<short> m_ids;

		bool m_tabIsOpen = false;

		Fields () {
			// get settings
			m_totalButtons = Mod::get()->getSettingValue<int64_t>("max-count");
			
			m_isFreezeMode = Mod::get()->getSavedValue<bool>("is-freezed", false);
			
			// load data
			auto saveStr = Mod::get()->getSavedValue<std::string>("recent");
			std::istringstream ss(saveStr);
			std::string token;
			std::set<short> idsSet;
			for (int i = 0; std::getline(ss, token, ',') && i < m_totalButtons;) {
				short id = std::atoi(token.c_str());
				if(id > 0 && idsSet.insert(id).second) {
					m_ids.push_back(id);
					i++;
				}
			}
		};

		~Fields () {
			// save data
			std::string save;
			for (short id : m_ids) {
				save += std::to_string(id) + ",";
			}
			Mod::get()->setSavedValue<std::string>("recent", save);
			Mod::get()->setSavedValue<bool>("is-freezed", m_isFreezeMode);
		};
	};

	// custom selector for create buttons in my tab
	void onItemClick(CCObject* sender) {
		auto cmi = static_cast<CreateMenuItem*>(sender);
		auto selInfo = static_cast<SelInfo*>(cmi->getUserObject("selInfo"_spr));

		(cmi->m_pListener->*(selInfo->m_defaultSelector))(sender); // call original selector

		if (this->m_selectedObjectIndex == cmi->m_objectID) {
			setColorToCreateButton(cmi, false);
			m_fields->m_activeBtn = cmi;
		} else {
			setColorToCreateButton(cmi, true);
			m_fields->m_activeBtn = nullptr;
		}
	}

	// selector for delete button in my tab
	void onDeleteClick(CCObject*) {
		if (!m_fields->m_activeBtn) return;

		handleNewObject(m_fields->m_activeBtn->m_objectID, true);

		// remove from tab
		m_fields->m_myBar->m_buttonArray->removeObject(m_fields->m_activeBtn);

		reloadBar(false); // to show changes
		onItemClick(m_fields->m_activeBtn); // deselect button
		unregisterButton(m_fields->m_activeBtn);
		m_fields->m_activeBtn = nullptr;
	}

	// selector for freeze button in my tab
	void onFreezeClick(CCObject* btn) {
		m_fields->m_isFreezeMode = !m_fields->m_isFreezeMode;
		setColorToCreateButton(static_cast<CreateMenuItem*>(btn), !m_fields->m_isFreezeMode);
	}

	// get create button with the right color and my custom selector
	CreateMenuItem* advancedGetCreateBtn(int id) {
		auto cmi = getCreateBtn(id, DARKER_BUTTONS.contains(id) ? 5 : 4);
		cmi->setUserObject("selInfo"_spr, new SelInfo(cmi->m_pfnSelector));
		cmi->m_pfnSelector = menu_selector(MyEditorUI::onItemClick); 
		return cmi;
	}

	CreateMenuItem* getDeleteButton() {
		auto btnSpr = ButtonSprite::create(CCSprite::createWithSpriteFrameName("edit_delCBtn_001.png"), 32, 0, 32, 1, true, "GJ_button_06.png", true, 1);
		auto cmi = CreateMenuItem::create(btnSpr, nullptr, this, menu_selector(MyEditorUI::onDeleteClick));
		cmi->m_objectID = 0;
		return cmi;
	}

	CreateMenuItem* getFreezeButton() {
		auto btnSpr = ButtonSprite::create(CCSprite::create("snowflake.png"_spr), 32, 0, 32, 1, true, "GJ_button_02.png", true, 1);
		auto cmi = CreateMenuItem::create(btnSpr, nullptr, this, menu_selector(MyEditorUI::onFreezeClick));
		cmi->m_objectID = 0;
		if (m_fields->m_isFreezeMode) {
			setColorToCreateButton(cmi, false);
		}
		return cmi;
	}

	$override
	bool init(LevelEditorLayer* editorLayer) {
		if (!EditorUI::init(editorLayer)) return false;

		m_fields->m_deleteBtn = getDeleteButton();
		if (Mod::get()->getSettingValue<bool>("show-freeze-btn")) {
			m_fields->m_freezeBtn = getFreezeButton();
		} else {
			m_fields->m_isFreezeMode = false;
		}

		// note: EditorTab is actually a good old EditButtonBar, 
		// note: Tab and Mode are some EditorTabApi abstractions, not even CCNode
		auto buildMode = alpha::editor_tabs::getMode(alpha::editor_tabs::Build);
		auto myTabNode = alpha::editor_tabs::EditorTab::create(CCArray::create(), 30, true);
		auto myTab = buildMode->createTab("recent-objects-tab"_spr, myTabNode, CCSprite::createWithSpriteFrameName("GJ_sRecentIcon_001.png"));

		m_fields->m_myBar = myTabNode;
		m_fields->m_reloadRequired = true;

		myTabNode->addEventListener(alpha::editor_tabs::Tab::SwitchTabEvent(myTab), [this] (bool show) {
            auto f = m_fields.self();
			if (!show) { // means other tab was opened
				f->m_tabIsOpen = false;
				return;
			};
			if (f->m_tabIsOpen && f->m_myBar->m_buttonArray->count()) return; // means my tab was already opened
			f->m_tabIsOpen = true;

			if (f->m_reloadRequired || !f->m_myBar->m_buttonArray->count()) {
				reloadBar();
				f->m_reloadRequired = false;
				updateCreateMenu(false); // false - no jump to another page
			}
			activateButtonOnMyBar();
        });
		return true;
	}

	// take ids from m_fields->m_rList and create a bar with buttons of objects with these ids
	void reloadBar(bool fullReload=true) {
		if (fullReload) {
			// unregister old buttons
			for (auto* btn : CCArrayExt<CreateMenuItem*>(m_fields->m_myBar->m_buttonArray)) {
				if (btn->m_objectID == 0) break;
				unregisterButton(btn);
			}
			// clear old buttons
			m_fields->m_myBar->m_buttonArray->removeAllObjects();
			
			// add new buttons
			for (auto id : m_fields->m_ids) {
				auto btn = advancedGetCreateBtn(id);
				m_fields->m_myBar->m_buttonArray->addObject(btn);
			}
			m_fields->m_myBar->m_buttonArray->addObject(m_fields->m_deleteBtn); // add delete button
			if (m_fields->m_freezeBtn) {
				m_fields->m_myBar->m_buttonArray->addObject(m_fields->m_freezeBtn); // add freeze button
			}
		}

		auto cols = GameManager::sharedState()->getIntGameVariable("0049");
		auto rows = GameManager::sharedState()->getIntGameVariable("0050");
		m_fields->m_myBar->loadFromItems(m_fields->m_myBar->m_buttonArray, cols, rows, true); // reload
	}


	void setColorToCreateButton(CreateMenuItem* cmi, bool isBright) {
		// ! mostly decompiled code of EditorUI::updateCreateMenu() that sets the color

		ccColor3B color = isBright ? ccc3(255, 255, 255) : ccc3(127, 127, 127);
		if (auto spr = cmi->getChildByType<ButtonSprite>(0)) {
			if (spr->m_subBGSprite) {
				spr->m_subBGSprite->setColor(color); // button bg sprite
			}
			if (auto gameObj = typeinfo_cast<GameObject*>(spr->m_subSprite)) {
				int objId;
				if (gameObj->m_classType == GameObjectClassType::Effect) {
					bool cVar14;
					if (gameObj->m_customColorType == 0) {
						cVar14 = gameObj->m_maybeNotColorable;
					} else {
						cVar14 = (gameObj->m_customColorType == 1);
					}
					if (cVar14 || gameObj->m_colorSprite || 
						gameObj->m_baseColor->m_defaultColorID == 0x3ec || 
						gameObj->m_baseColor->m_defaultColorID == 0x0  || 
						/* (*(char *)(gameObj + 0xdf) == '\0') */ false) {
						goto LAB_14010da56;
					}
					color = isBright ? ccc3(200, 200, 255) : ccc3(100, 100, 127);
					goto LAB_14010dac2;
				}
	LAB_14010da56:
				objId = gameObj->m_objectID;
				bool bVar12;
				if (objId < 0x531) {
					if (((objId == 0x530) || (objId == 0x396)) || (objId == 0x397)) goto LAB_14010daad;
					bVar12 = (objId == 0x52f);
	LAB_14010da89:
					if (bVar12) goto LAB_14010daad;
					auto piVar3 = gameObj->m_baseColor;
					if (piVar3 != 0) {
						objId = piVar3->m_colorID;
						if ((piVar3->m_defaultColorID == objId) || (objId == 0x0)) {
							objId = piVar3->m_defaultColorID;
						}
						if (objId == 0x3f2) goto LAB_14010daad;
					}
				}
				else {
					if (objId != 0x630) {
						bVar12 = (objId == 0x7dc);
						goto LAB_14010da89;
					}
	LAB_14010daad:
					color = isBright ? ccc3(0, 0, 0) : ccc3(127, 127, 127);
				}
	LAB_14010dac2:
				gameObj->setObjectColor(color);
				color = isBright ? ccc3(200, 200, 255) : ccc3(100, 100, 127);
				gameObj->setChildColor(color);

			} else if (spr->m_subSprite) {
				spr->m_subSprite->setColor(color);
			}
		}
	}

	// make button on my bar activated if its object is selected in another tab now
	void activateButtonOnMyBar() {
		m_fields->m_activeBtn = nullptr;
		for (unsigned i = 0; i < m_fields->m_myBar->m_buttonArray->count(); i++) {
			auto cmi = static_cast<CreateMenuItem*>(m_fields->m_myBar->m_buttonArray->objectAtIndex(i));
			if (cmi->m_objectID == 0) break; // reached delete button
			if (cmi->m_objectID == m_selectedObjectIndex) {
				setColorToCreateButton(cmi, false);
				m_fields->m_activeBtn = cmi;
				break;
			}
		}
	}

	void unregisterButton(CreateMenuItem* cmi) {
		for (int iter = m_createButtonArray->count() - 1; iter >= 0; iter--) {
			if (cmi == m_createButtonArray->objectAtIndex(iter)) {
				m_createButtonArray->removeObjectAtIndex(iter);
				break;
			}
		}
	}

	$override
	bool onCreate() {
		bool ret = EditorUI::onCreate();
		if (!m_fields->m_isFreezeMode) {
			short objId = m_selectedObjectIndex;
			if (objId > 0) {
				handleNewObject(objId);
				m_fields->m_reloadRequired = true;
			}
		}
		return ret;
	}

	void handleNewObject(short objId, bool isDelete=false) {
		auto f = m_fields.self();
		auto it = std::find(f->m_ids.begin(), f->m_ids.end(), objId);
		if (it != f->m_ids.end()) {
			if (isDelete) {
				f->m_ids.erase(it);
			} else {
				f->m_ids.erase(it);
				f->m_ids.push_front(objId);
			}
		} else if (!isDelete) {
			if (f->m_ids.size() >= f->m_totalButtons) {
				f->m_ids.pop_back();
			}
			f->m_ids.push_front(objId);
		}
	}
};