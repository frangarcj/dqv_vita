// game/MenuPortItemTable_helpers.cpp -- OWNER: WP4b.  Nested helper classes of MenuPortItemTable.cs (StatusIconChanger, ItemNumCTRL, ICityMap, IBetText, ...).
#include "game/MenuPortItemTable.hpp"
#include "utils/logger.h"

MenuPortItemTable::StatusIconChanger::StatusIconChanger(Material* target, MenuParts::IBasePtr sinidoku, MenuParts::IBasePtr noroi) {
  m_intChanger = [target, sinidoku, noroi](int value) {
    sinidoku->m_intChanger(value & 3);
    noroi->m_intChanger(((value >> 2) & 1) * 3);
    target->color = MenuParts::s_colorList[value >> 16];
  };
}

MenuPortItemTable::ItemNumCTRL::ItemNumCTRL(IntChanger num2, IntChanger num1) : m_num2(num2), m_num1(num1) { m_intChanger = [this](int v) { Changer(v); }; }

void MenuPortItemTable::ItemNumCTRL::Changer(int value) {
  if (value > 1) {
    int num = value / 10 % 10;
    int num2 = value % 10;
    m_num2((num == 0) ? 1 : (num * 16));
    m_num1(num2 * 16);
  } else {
    m_num2(1);
    m_num1(1);
  }
}

MenuPortItemTable::ICityMap::ICityMap(MenuPortItem* item, MenuParts* posf, Transform* root) {
  m_stringChanger = [this, item, posf, root](const std::string& value) {
    MenuParts* menuParts = MenuParts::CreateFromTexture("Menu/map/" + value, true, 0.75f);
    menuParts->Build(0, 0, 2.f, 12.f, -2.f);
    menuParts->transform()->localScale = Vector3(0.99f, 0.99f, 0.99f);
    menuParts->transform()->SetParent(root);
    posf->transform()->SetParent(menuParts->transform());
    item->AddParts(menuParts);
    m_self = menuParts->transform();
  };
}

MenuPortItemTable::IBetText::IBetText(TextMesh* textMesh) {
  static const char* s_replace[8][2] = { { "@0", "</color>" }, { "@1", "<color=#ff84ffff>" }, { "@2", "<color=#31ceffff>" }, { "@3", "<color=#84ff84ff>" },
                                         { "@4", "<color=#ffc542ff>" }, { "@5", "<color=#ff4242ff>" }, { "@6", "<color=#4280ffff>" }, { "@7", "<color=#ffff00ff>" } };
  m_stringChanger = [textMesh](const std::string& text) {
    std::string s = text;
    for (int i = 0; i < 8; i++) {
      std::string from = s_replace[i][0], to = s_replace[i][1];
      for (size_t p = s.find(from); p != std::string::npos; p = s.find(from, p + to.size())) s.replace(p, from.size(), to);
    }
    textMesh->text = s;
  };
}

const MenuPortItemTable::NAME_BUTTON_PARAM MenuPortItemTable::name_button_param[5] = { { 4, 382.f, 67.f }, { 5, 382.f, 67.f }, { 5, 434.f, 67.f }, { 6, 434.f, 67.f }, { 5, 412.f, 67.f } };
